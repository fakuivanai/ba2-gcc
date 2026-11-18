#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Check BA atomic capability policy and incompatible LTO version rejection.

This compiles, assembles and links controls. It executes no target code.
"""
import argparse
import datetime
import hashlib
import json
import os
from pathlib import Path
import re
import shlex
import struct
import subprocess


class CheckFailure(RuntimeError):
    pass


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--new', type=Path, required=True, help='Fresh compiler prefix with the atomic gate')
    parser.add_argument('--previous', type=Path, help='Immutable pre-gate GCC 15 prefix, not the GCC 4.7 SDK')
    parser.add_argument('--tools', type=Path, required=True, help='Directory containing ba-elf-objcopy and ba-elf-nm')
    parser.add_argument('--output', type=Path, required=True, help='Fresh output directory')
    parser.add_argument('--fixtures', type=Path, default=Path(__file__).resolve().parents[1] / 'tests/target-capabilities')
    parser.add_argument('--worker-prefix', type=Path, help='JSON command array ending in --')
    parser.add_argument('--timeout', type=int, default=120, help='Seconds per leased compile or link')
    parser.add_argument('--new-lto-version',
                        help="Default: the new compiler's major version and BA LTO minor 2")
    parser.add_argument('--previous-lto-version', default='15.1')
    parser.add_argument('--runtime-rmw-only', action='store_true',
                        help='After runtime install, check only expected missing word RMW helpers; do not repeat frontend controls')
    args = parser.parse_args()
    if not args.runtime_rmw_only and args.previous is None:
        parser.error('--previous is required for frontend/LTO controls')
    for key in ['new', 'tools', 'output', 'fixtures']:
        setattr(args, key, getattr(args, key).resolve())
    if args.previous:
        args.previous = args.previous.resolve()
    if args.output.exists():
        raise SystemExit('Refusing to overwrite an existing qualification attempt')
    args.output.mkdir(parents=True)
    worker = json.loads(args.worker_prefix.read_text()) if args.worker_prefix else []
    if worker and worker[-1] != '--':
        raise SystemExit('worker-prefix must end in --')
    prefixes = {'new': args.new}
    if args.previous:
        prefixes['previous'] = args.previous
    compilers = {(label, language): prefix / 'bin' / ('ba-elf-g++' if language == 'cxx' else 'ba-elf-gcc')
                 for label, prefix in prefixes.items() for language in ['c', 'cxx']}
    versions = {label: subprocess.run([str(prefix / 'bin/ba-elf-gcc'), '-dumpfullversion'], check=True,
                                      capture_output=True, text=True).stdout.strip()
                for label, prefix in prefixes.items()}
    if args.new_lto_version is None:
        args.new_lto_version = versions['new'].split('.')[0] + '.2'
    expected_frontends = {(label, tool): (prefix / 'libexec/gcc/ba-elf' / versions[label] / tool).resolve()
                          for label, prefix in prefixes.items() for tool in ['cc1', 'cc1plus', 'lto1', 'lto-wrapper']}
    report = dict(scope='Compile/link qualification only; no physical atomic instruction availability or target execution claim.',
                  target_execution='not performed',
                  started_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(), complete=False,
                  compiler_prefixes={label: str(prefix) for label, prefix in prefixes.items()},
                  input_hashes={str(path): digest(path) for path in [Path(__file__), *sorted(args.fixtures.glob('*')), *compilers.values(), *expected_frontends.values()]},
                  expected_frontends=[dict(compiler=label, tool=tool, path=str(path), sha256=digest(path))
                                      for (label, tool), path in expected_frontends.items()],
                  calls=[], capability_cases=[], lto_cases=[], native_cases=[])
    receipt = args.output / 'receipt.json'
    environment = os.environ.copy()
    environment['LC_ALL'] = 'C'

    def save():
        receipt.write_text(json.dumps(report, indent=2) + '\n')

    def require(condition, message):
        if not condition:
            raise CheckFailure(message)

    def run(command, directory, name, compiler=None, expect_success=True, leased=True):
        directory.mkdir(parents=True, exist_ok=True)
        command = list(map(str, command))
        if leased:
            command = ['timeout', '--verbose', '--signal=TERM', '--kill-after=10', str(args.timeout), *command]
            if worker:
                command = [*worker[:-1], '--label', 'target-capability-' + name, '--', *command]
        path = directory / (name + '.log')
        with path.open('w') as stream:
            completed = subprocess.run(command, cwd=directory, env=environment, stdout=stream, stderr=subprocess.STDOUT)
        frontends = []
        for line in path.read_text(errors='replace').splitlines():
            try:
                tokens = shlex.split(line)
            except ValueError:
                continue
            if not tokens or Path(tokens[0]).name not in {'cc1', 'cc1plus', 'lto1', 'lto-wrapper'}:
                continue
            tool = Path(tokens[0]).resolve()
            if tool.is_file():
                frontends.append(dict(tool=tool.name, path=str(tool), sha256=digest(tool)))
        row = dict(name=name, command=command, returncode=completed.returncode,
                   log=str(path.relative_to(args.output)), compiler=compiler, actual_frontends=frontends)
        report['calls'].append(row)
        save()
        if compiler:
            require(all(Path(item['path']) == expected_frontends[compiler, item['tool']]
                        and item['sha256'] == report['input_hashes'][str(expected_frontends[compiler, item['tool']])]
                        for item in frontends), name + ': frontend differs from the explicit prefix dependency')
            if '-c' in command or '-S' in command:
                expected_tool = 'cc1plus' if any(Path(token).name == 'ba-elf-g++' for token in command) else 'cc1'
                require(any(item['tool'] == expected_tool for item in frontends),
                        name + ': verbose compile log did not identify the actual frontend')
        if expect_success:
            require(completed.returncode == 0, name + ': command failed; original log retained')
        return row, path.read_text(errors='replace')

    def compiler_command(label, language):
        return [compilers[label, language], '-v']

    try:
        if args.runtime_rmw_only:
            directory = args.output / 'runtime-rmw'
            obj = directory / 'word-rmw.o'
            flags = ['-march=ba2', '-mcpu=jn51xx', '-mredzone-size=4', '-O2', '-fno-lto']
            run([*compiler_command('new', 'c'), *flags, '-c', args.fixtures / 'word-rmw.c', '-o', obj],
                directory, 'compile', compiler='new')
            row, log = run([*compiler_command('new', 'c'), *flags, obj, '-o', directory / 'program.elf'],
                           directory, 'link', compiler='new', expect_success=False)
            require(row['returncode'] != 0 and 'undefined reference' in log
                    and re.search(r'__(?:sync|atomic)_(?:val_compare_and_swap|compare_exchange|add_and_fetch)_4', log),
                    'Runtime RMW link did not fail for the specific missing word helper')
            require(not re.search(r'cannot find.*(?:crt|libgcc|libc|libm)', log),
                    'Runtime RMW control failed because the ordinary runtime was not installed')
            report.update(complete=True, runtime_rmw_outcome='specific-missing-helper-link-rejection',
                          finished_utc=datetime.datetime.now(datetime.timezone.utc).isoformat())
            save()
            print('Specific missing word RMW helper link rejection verified', flush=True)
            return 0
        matrix = [
            ('ba22-default', ['-mcpu=ba22'], True),
            ('ba25-default', ['-mcpu=ba25'], True),
            ('ba21-default', ['-mcpu=ba21'], True),
            ('generic-off', ['-mcpu=ba22', '-mno-hard-atomics'], False),
            ('generic-off-before-cpu', ['-mno-hard-atomics', '-mcpu=ba22'], False),
            ('jn-default', ['-mcpu=jn51xx'], False),
            ('jn-on', ['-mcpu=jn51xx', '-mhard-atomics'], True),
            ('jn-on-before-cpu', ['-mhard-atomics', '-mcpu=jn51xx'], True),
            ('jn-last-off', ['-mcpu=jn51xx', '-mhard-atomics', '-mno-hard-atomics'], False),
            ('jn-last-on', ['-mcpu=jn51xx', '-mno-hard-atomics', '-mhard-atomics'], True),
        ]
        for name, feature_flags, enabled in matrix:
            directory = args.output / name
            flags = ['-march=ba2', '-mredzone-size=4', *feature_flags, '-O2']
            constants = directory / 'constants.o'
            run([*compiler_command('new', 'c'), *flags, '-c', args.fixtures / 'constants.c', '-o', constants],
                directory, 'constants', compiler='new')
            raw = directory / 'constants.bin'
            run([args.tools / 'ba-elf-objcopy', '-O', 'binary', '-j', '.capability', constants, raw],
                directory, 'extract', leased=False)
            endian = {1: '<', 2: '>'}.get(constants.read_bytes()[5])
            require(endian is not None and len(raw.read_bytes()) == 20, name + ': unexpected ELF data encoding or capability layout')
            values = list(struct.unpack(endian + '5I', raw.read_bytes()))
            expected = [1, 2, 2, 1, 1] if enabled else [0, 1, 1, 0, 0]
            require(values == expected, name + ': capability constants differ: ' + repr(values))
            assembly = directory / 'operations.s'
            run([*compiler_command('new', 'c'), *flags, '-S', args.fixtures / 'operations.c', '-o', assembly],
                directory, 'operations-assembly', compiler='new')
            opcodes = re.findall(r'\bb(?:[ngtw])?\.(aadd|cmpxchg)\b', assembly.read_text())
            require(('aadd' in opcodes and 'cmpxchg' in opcodes) if enabled else not opcodes,
                    name + ': optional opcode presence differs from policy')
            obj = directory / 'operations.o'
            run([*compiler_command('new', 'c'), *flags, '-c', args.fixtures / 'operations.c', '-o', obj],
                directory, 'operations-object', compiler='new')
            _, symbols = run([args.tools / 'ba-elf-nm', '-u', obj], directory, 'undefined-symbols', leased=False)
            references = sorted(set(re.findall(r'\b__(?:sync|atomic)_[A-Za-z0-9_]+', symbols)))
            if not enabled:
                require(any(re.search(r'(?:val_compare_and_swap|compare_exchange|add_and_fetch)_4$', item) for item in references),
                        name + ': gate-off RMW operations did not retain expected real word library references')
            report['capability_cases'].append(dict(name=name, flags=feature_flags, enabled=enabled,
                                                   constants=values, optional_opcode_count={opcode: opcodes.count(opcode) for opcode in ['cmpxchg', 'aadd']},
                                                   undefined_atomic_helpers=references))
            save()
            print(name, 'capability policy verified', flush=True)

        sources = {'c': args.fixtures / 'lto-c.c', 'cxx': args.fixtures / 'lto-cxx.C'}
        for cpu in ['ba22', 'jn51xx']:
            for language, source in sources.items():
                directory = args.output / ('lto-' + cpu + '-' + language)
                flags = ['-march=ba2', '-mcpu=' + cpu, '-mredzone-size=4', '-O2']
                objects = {}
                for writer in ['previous', 'new']:
                    obj = directory / (writer + '.o')
                    run([*compiler_command(writer, language), *flags, '-flto=1', '-fno-fat-lto-objects', '-c', source, '-o', obj],
                        directory, writer + '-compile', compiler=writer)
                    objects[writer] = obj
                for writer in ['previous', 'new']:
                    for reader in ['previous', 'new']:
                        name = writer + '-to-' + reader
                        program = directory / (name + '.elf')
                        row, log = run([*compiler_command(reader, language), *flags, '-flto=1', '-nostdlib',
                                        '-Wl,-e,main', '-Wl,-Ttext,0x80000', objects[writer], '-o', program],
                                       directory, name, compiler=reader, expect_success=False)
                        if writer == reader:
                            require(row['returncode'] == 0 and program.is_file(), name + ': same-version slim LTO link failed')
                            require(any(item['tool'] == 'lto1' for item in row['actual_frontends']), name + ': no actual lto1 selection observed')
                            outcome = 'same-version-positive'
                        else:
                            actual = args.new_lto_version if writer == 'new' else args.previous_lto_version
                            expected = args.new_lto_version if reader == 'new' else args.previous_lto_version
                            pattern = (r'generated with LTO version\s+' + re.escape(actual)
                                       + r'\s+instead of (?:the )?expected\s+' + re.escape(expected))
                            require(row['returncode'] != 0 and re.search(pattern, log, re.S),
                                    name + ': missing exact incompatible LTO version diagnostic')
                            outcome = 'specific-version-rejection'
                        report['lto_cases'].append(dict(cpu=cpu, language=language, writer=writer, reader=reader,
                                                        outcome=outcome, returncode=row['returncode']))
                        save()
                if cpu == 'jn51xx':
                    obj = directory / 'native.o'
                    run([*compiler_command('new', language), *flags, '-fno-lto', '-c', source, '-o', obj],
                        directory, 'native-compile', compiler='new')
                    row, _ = run([*compiler_command('new', language), *flags, '-fno-lto', '-nostdlib',
                                  '-Wl,-e,main', '-Wl,-Ttext,0x80000', obj, '-o', directory / 'native.elf'],
                                 directory, 'native-link', compiler='new')
                    report['native_cases'].append(dict(language=language, returncode=row['returncode']))
                    save()
                print(cpu, language, 'LTO directions verified', flush=True)
        report['complete'] = True
        report['finished_utc'] = datetime.datetime.now(datetime.timezone.utc).isoformat()
        save()
        return 0
    except (CheckFailure, OSError) as error:
        report.update(complete=False, failure=str(error),
                      finished_utc=datetime.datetime.now(datetime.timezone.utc).isoformat())
        save()
        print(str(error), flush=True)
        return 1


if __name__ == '__main__':
    raise SystemExit(main())

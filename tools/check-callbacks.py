#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Run bounded BA2 callback controls and retain RTL, assembly and CFI evidence."""
import argparse
import datetime
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess
import time


ROOT = Path(__file__).resolve().parents[1]
TARGET_FLAGS = '-march=ba2 -mcpu=jn51xx -mredzone-size=4 -fshort-enums'
AGGRESSIVE = ['-O3', '-fomit-frame-pointer', '-funroll-loops', '-fpeel-loops',
              '-ftracer', '-finline-functions']
WRAPS = ['-Wl,-wrap,exit', '-Wl,-wrap,_exit', '-Wl,-wrap,main', '-Wl,-wrap,abort']


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def frame_metrics(directory):
    """Summarize observations for review without certifying unwind correctness."""
    symbols = {}
    for line in (directory / 'symbols.log').read_text().splitlines():
        match = re.match(r'\s*\d+:\s+([0-9a-fA-F]+)\s+(\S+)\s+FUNC\s+\S+\s+\S+\s+\S+\s+(\S+)', line)
        if match:
            address, size, name = match.groups()
            if name in {'indirect_void', 'indirect_value', 'direct_value'}:
                symbols[name] = dict(address=int(address, 16), code_bytes=int(size, 16 if size.startswith('0x') else 10))
    frames = (directory / 'frames.log').read_text()
    disassembly = (directory / 'disassembly.log').read_text()
    for name, entry in symbols.items():
        start, end = entry['address'], entry['address'] + entry['code_bytes']
        lines = []
        for line in disassembly.splitlines():
            match = re.match(r'\s*([0-9a-fA-F]+):\s+(?:[0-9a-fA-F]{2}\s+)+\s*(.*)', line)
            if match and start <= int(match.group(1), 16) < end:
                lines.append(match.group(2))
        entry['r15_instruction_observations'] = [line for line in lines if re.search(r'\br15\b', line)]
        entry['indirect_call_instructions'] = [line for line in lines if re.search(r'\b(?:b|bn)\.jalr\b', line)]
        for block in re.split(r'(?=^.*FDE.*pc=)', frames, flags=re.M):
            match = re.search(r'FDE.*pc=([0-9a-fA-F]+)\.\.([0-9a-fA-F]+)', block)
            if match and int(match.group(1), 16) == start:
                offsets = [int(value) for value in re.findall(r'DW_CFA_def_cfa_offset:\s*(\d+)', block)]
                entry['maximum_recorded_cfa_offset'] = max(offsets, default=0)
                entry['r15_cfa_observations'] = [line.strip() for line in block.splitlines()
                                                if re.search(r'DW_CFA_.*\br15\b', line)]
                break
    return symbols


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--new', type=Path, required=True, help='Compiler/runtime prefix under test')
    parser.add_argument('--baseline', type=Path, required=True, help='Earlier modern prefix for frame comparison')
    parser.add_argument('--legacy', type=Path, required=True, help='GCC 4.7 SDK prefix for native mixed calls')
    parser.add_argument('--frontend-dir', type=Path, required=True, help='Expected new cc1, cc1plus and lto1 directory')
    parser.add_argument('--model', type=Path, required=True)
    parser.add_argument('--linker-script', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--fixtures', type=Path, default=ROOT / 'tests/callbacks')
    parser.add_argument('--wrapper', type=Path, help='Optional existing native exit-wrapper object')
    parser.add_argument('--worker-prefix', type=Path, help='JSON command array ending in --')
    parser.add_argument('--tool-prefix', default='ba-elf')
    parser.add_argument('--readelf', type=Path)
    parser.add_argument('--objdump', type=Path)
    parser.add_argument('--target-flags', default=TARGET_FLAGS)
    parser.add_argument('--model-profile', default='compiler')
    parser.add_argument('--max-steps', type=int, default=1000000)
    parser.add_argument('--timeout', type=int, default=90, help='Seconds inside a worker lease')
    args = parser.parse_args()
    for key, value in vars(args).items():
        if isinstance(value, Path):
            setattr(args, key, value.resolve())
    if args.max_steps <= 0 or args.timeout <= 0:
        parser.error('step and timeout budgets must be positive')
    if args.output.exists():
        parser.error('choose a fresh output directory')
    for protected in [ROOT, args.new, args.baseline, args.legacy]:
        if args.output == protected or protected in args.output.parents:
            parser.error('output must be outside the source tree and compiler prefixes')
    args.readelf = args.readelf or args.legacy / ('bin/' + args.tool_prefix + '-readelf')
    args.objdump = args.objdump or args.legacy / ('bin/' + args.tool_prefix + '-objdump')
    target = shlex.split(args.target_flags)
    compilers = {name: [str(prefix / ('bin/' + args.tool_prefix + '-' + language))]
                 for name, prefix, language in [('new_cc', args.new, 'gcc'), ('new_cxx', args.new, 'g++'),
                                                ('baseline_cc', args.baseline, 'gcc'), ('legacy_cc', args.legacy, 'gcc')]}
    expected = {name: (args.frontend_dir / name).resolve() for name in ['cc1', 'cc1plus', 'lto1']}
    prefix = json.loads(args.worker_prefix.read_text()) if args.worker_prefix else []
    if prefix and (not isinstance(prefix, list) or prefix[-1] != '--'):
        parser.error('worker prefix must be a command array ending in --')
    args.output.mkdir(parents=True)
    record = dict(started_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),
                  qualification='These controls cover newly compiled callers. Already compiled legacy callers receiving a trampoline remain outside this mitigation.',
                  compilers=compilers, runtime_prefix=str(args.new), target_flags=target,
                  model_profile=args.model_profile, max_steps=args.max_steps, timeout_seconds=args.timeout,
                  external_dependencies='The checker uses configured compiler drivers, linker and runtimes; it does not rebuild a standalone toolchain.',
                  input_hashes={str(path): digest(path) for path in [Path(__file__), args.model, args.linker_script,
                                 args.readelf, args.objdump, *expected.values(),
                                 *[Path(command[0]) for command in compilers.values()],
                                 *([args.worker_prefix] if args.worker_prefix else []),
                                 *sorted(args.fixtures.glob('*.[cC]'))]},
                  calls=[], programs=[], frame_inspections=[], actual_new_frontends=[])

    def save():
        (args.output / 'receipt.json').write_text(json.dumps(record, indent=2) + '\n')

    def run(command, directory, name, leased=True, compiler=None):
        directory.mkdir(parents=True, exist_ok=True)
        command = list(map(str, command))
        timed = ['timeout', '--verbose', '--signal=TERM', '--kill-after=10', str(args.timeout), *command]
        full = (prefix[:-1] + ['--label', 'callback-' + name, '--', *timed] if prefix
                else ['nice', '-n', '10', *timed]) if leased else command
        log = directory / (name + '.log')
        started = time.monotonic()
        with log.open('w') as stream:
            completed = subprocess.run(full, cwd=directory, stdout=stream, stderr=subprocess.STDOUT)
        frontends = []
        for line in log.read_text(errors='replace').splitlines():
            try:
                tokens = shlex.split(line)
            except ValueError:
                continue
            if not tokens or Path(tokens[0]).name not in {'cc1', 'cc1plus', 'lto1', 'lto-wrapper'}:
                continue
            path = Path(tokens[0]).resolve()
            if path.is_file():
                item = dict(tool=path.name, path=str(path), sha256=digest(path), compiler=compiler)
                frontends.append(item)
                if compiler and compiler.startswith('new_'):
                    record['actual_new_frontends'].append(item)
                    if path.name in expected:
                        item['matches_expected_frontend'] = (path == expected[path.name]
                            and item['sha256'] == record['input_hashes'][str(expected[path.name])])
        record['calls'].append(dict(name=name, command=full, returncode=completed.returncode,
                                    elapsed_seconds=time.monotonic() - started, log=str(log),
                                    log_sha256=digest(log), actual_frontends=frontends))
        save()
        if any(item.get('matches_expected_frontend') is False for item in frontends):
            raise RuntimeError('unexpected frontend selected; failed attempt is retained')
        return completed.returncode

    def compile_object(compiler, source, directory, name, flags):
        destination = directory / (name + '.o')
        native = [] if any(flag.startswith('-flto') for flag in flags) else ['-fno-lto']
        command = [*compilers[compiler], '-v', *target, *flags, *native, '-save-temps',
                   '-fdump-rtl-expand', '-fdump-rtl-pro_and_epilogue', '-c', source, '-o', destination]
        return destination, run(command, directory, name + '-compile', compiler=compiler)

    def inspect(obj, directory):
        statuses = [run([args.readelf, '--debug-dump=frames', obj], directory, 'frames', False),
                    run([args.readelf, '--wide', '--symbols', obj], directory, 'symbols', False),
                    run([args.objdump, '-dr', obj], directory, 'disassembly', False)]
        return statuses

    def finish(name, directory, objects, compiler, statuses, flags):
        program = directory / 'program.elf'
        state = dict(name=name, compile_returncodes=statuses)
        if all(status == 0 for status in statuses):
            status = run([*compilers[compiler], '-v', *target, *flags, *objects, wrapper,
                          *WRAPS, '-Wl,-T,' + str(args.linker_script), '-lm', '-o', program],
                         directory, name + '-link', compiler=compiler)
            state['link_returncode'] = status
            if status == 0:
                state['elf_sha256'] = digest(program)
                result_path = directory / 'result.json'
                state['execution_returncode'] = run([args.model, '--profile', args.model_profile,
                    '--max-steps', str(args.max_steps), '--result', result_path, program], directory, name + '-execute')
                result = json.loads(result_path.read_text()) if result_path.exists() else {}
                state['result'] = {key: result.get(key) for key in ['source_build_id', 'status', 'exit_code', 'steps', 'error']}
                if result_path.exists():
                    state['result_sha256'] = digest(result_path)
                state['inspection_returncodes'] = inspect(program, directory)
        result = state.get('result', {})
        state['pass'] = (state.get('execution_returncode') == 0 and result.get('status') == 'exit'
                         and result.get('exit_code') == 0 and all(value == 0 for value in state.get('inspection_returncodes', [1])))
        record['programs'].append(state)
        save()
        print(name, 'pass', state['pass'], 'status', result.get('status'), 'exit', result.get('exit_code'), flush=True)

    # Verify the native mixed-call comparator is the requested SDK generation.
    for name in ['new_cc', 'new_cxx', 'baseline_cc', 'legacy_cc']:
        directory = args.output / 'compiler-versions'
        if run([*compilers[name], '--version'], directory, name, compiler=name) != 0:
            raise RuntimeError('compiler version query failed')
    legacy_version = (args.output / 'compiler-versions/legacy_cc.log').read_text()
    if not re.search(r'\b4\.7(?:\.|\b)', legacy_version):
        raise RuntimeError('legacy comparator must identify GCC 4.7')

    record['runtime_inputs'] = []
    for library in ['libgcc.a', 'libc.a', 'libm.a', 'libstdc++.a', 'libsupc++.a', 'crtbegin.o', 'crtend.o']:
        directory = args.output / 'runtime-inputs'
        name = library.replace('.', '-')
        status = run([*compilers['new_cxx'], '-print-file-name=' + library], directory, name)
        value = (directory / (name + '.log')).read_text().strip()
        path = Path(value)
        item = dict(name=library, query_returncode=status, path=value, found=status == 0 and path.is_file())
        if item['found']:
            item['sha256'] = digest(path)
        record['runtime_inputs'].append(item)
    save()

    wrapper = args.wrapper
    if wrapper is None:
        wrapper, status = compile_object('new_cc', args.fixtures / 'exit-wrapper.c',
                                          args.output / 'native-wrapper', 'wrapper', ['-O0', '-g'])
        if status != 0:
            raise RuntimeError('native exit wrapper failed to compile')
    record['native_wrapper'] = dict(path=str(wrapper), sha256=digest(wrapper), supplied=bool(args.wrapper))
    save()

    for source in ['trampoline-live-value.c', 'nestfunc-unsigned.c']:
        for option, flags in [('aggressive-o3', AGGRESSIVE), ('o3-debug', ['-O3', '-g'])]:
            name = Path(source).stem + '-' + option
            directory = args.output / name
            obj, status = compile_object('new_cc', args.fixtures / source, directory, 'input', flags)
            finish(name, directory, [obj], 'new_cc', [status], flags)
    for source, compiler, name in [('trampoline-live-value.c', 'new_cc', 'c-slim-lto'),
                                    ('lto-cxx.C', 'new_cxx', 'cxx-slim-lto')]:
        directory = args.output / name
        flags = ['-O3', '-g', '-flto=1', '-fno-fat-lto-objects']
        obj, status = compile_object(compiler, args.fixtures / source, directory, 'input', flags)
        finish(name, directory, [obj], compiler, [status], flags)
    directory = args.output / 'arguments'
    obj, status = compile_object('new_cc', args.fixtures / 'indirect-arguments.c', directory, 'input', ['-O3', '-g'])
    finish('arguments', directory, [obj], 'new_cc', [status], ['-O3', '-g'])

    for compiler, label, extra in [('baseline_cc', 'baseline', []), ('new_cc', 'new', []), ('new_cc', 'new-abi1', ['-mabi=1'])]:
        directory = args.output / ('frames-' + label)
        obj, status = compile_object(compiler, args.fixtures / 'indirect-frames.c', directory, 'frames',
                                     ['-O2', '-g', '-fexceptions', '-funwind-tables', *extra])
        entry = dict(name=label, compile_returncode=status)
        if status == 0:
            entry['inspection_returncodes'] = inspect(obj, directory)
            if all(value == 0 for value in entry['inspection_returncodes']):
                entry['observations'] = frame_metrics(directory)
        evidence = [*directory.glob('*.log'), *directory.glob('*.expand'), *directory.glob('*.pro_and_epilogue')]
        entry['evidence_hashes'] = {path.name: digest(path) for path in sorted(evidence)}
        record['frame_inspections'].append(entry)
        save()
    baseline_metrics = record['frame_inspections'][0].get('observations', {})
    new_metrics = record['frame_inspections'][1].get('observations', {})
    record['frame_growth_observations'] = {
        name: dict(code_bytes=new_metrics[name]['code_bytes'] - baseline_metrics[name]['code_bytes'],
                   recorded_cfa_bytes=new_metrics[name].get('maximum_recorded_cfa_offset', 0)
                       - baseline_metrics[name].get('maximum_recorded_cfa_offset', 0))
        for name in baseline_metrics.keys() & new_metrics.keys()}

    directory = args.output / 'unwind'
    c_obj, c_status = compile_object('new_cc', args.fixtures / 'unwind-caller.c', directory, 'caller', ['-O2', '-g', '-fexceptions', '-funwind-tables'])
    cpp_obj, cpp_status = compile_object('new_cxx', args.fixtures / 'unwind-main.C', directory, 'main', ['-O2', '-g', '-fexceptions', '-funwind-tables'])
    finish('unwind', directory, [c_obj, cpp_obj], 'new_cxx', [c_status, cpp_status], ['-O2', '-g'])
    for main_cc, callee_cc, name in [('legacy_cc', 'new_cc', 'legacy-caller-new-callee'), ('new_cc', 'legacy_cc', 'new-caller-legacy-callee')]:
        directory = args.output / name
        main_obj, main_status = compile_object(main_cc, args.fixtures / 'mixed-main.c', directory, 'main', ['-O2', '-g'])
        callee_obj, callee_status = compile_object(callee_cc, args.fixtures / 'mixed-callee.c', directory, 'callee', ['-O2', '-g'])
        finish(name, directory, [main_obj, callee_obj], 'new_cc', [main_status, callee_status], ['-O2', '-g'])

    observed = {item['tool'] for item in record['actual_new_frontends']}
    record.update(finished_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),
                  functional_checks_passed=all(item['pass'] for item in record['programs']),
                  expected_frontend_selection_observed={'cc1', 'cc1plus', 'lto1'} <= observed,
                  independent_frame_review='not performed by this checker',
                  qualification_complete=False,
                  review_scope='Independent review must check call-site r15 preservation and CFI. Asynchronous epilogue unwinding is outside these controls.')
    save()
    good_frames = all(item['compile_returncode'] == 0 and all(value == 0 for value in item.get('inspection_returncodes', [1])) for item in record['frame_inspections'])
    return 0 if record['functional_checks_passed'] and record['expected_frontend_selection_observed'] and good_frames else 1


if __name__ == '__main__':
    raise SystemExit(main())

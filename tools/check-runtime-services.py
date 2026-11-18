#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Run finite native and slim-LTO C++ runtime controls in a software model."""
import argparse
import datetime
import hashlib
import json
import os
from pathlib import Path
import shlex
import subprocess


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ['prefix', 'model', 'wrapper', 'linker-script', 'output']:
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--worker-prefix', type=Path)
    parser.add_argument('--variant', choices=['native', 'slim-lto'], action='append',
                        help='Run only the selected variant; default is both')
    parser.add_argument('--source', type=Path, default=Path(__file__).resolve().parents[1] / 'tests/callbacks/runtime-services.C')
    args = parser.parse_args()
    for name in ['prefix', 'model', 'wrapper', 'linker_script', 'output', 'source']:
        setattr(args, name, getattr(args, name).resolve())
    args.output.mkdir(parents=True, exist_ok=False)
    worker = json.loads(args.worker_prefix.read_text()) if args.worker_prefix else []
    if worker and worker[-1] != '--':
        raise SystemExit('worker-prefix must end in --')
    compiler = args.prefix / 'bin/ba-elf-g++'
    version = subprocess.run([str(compiler), '-dumpfullversion'], check=True,
                             capture_output=True, text=True).stdout.strip()
    expected = {tool: (args.prefix / 'libexec/gcc/ba-elf' / version / tool).resolve()
                for tool in ['cc1plus', 'lto1', 'lto-wrapper']}
    report = dict(started_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(), complete=False,
                  scope='Software-model runtime observations; no physical atomic-instruction claim.',
                  input_hashes={str(p): digest(p) for p in [Path(__file__), args.source, args.wrapper,
                                args.model, args.linker_script, compiler, *expected.values()]},
                  calls=[], programs=[])
    environment = os.environ.copy()
    environment['LC_ALL'] = 'C'

    def save():
        (args.output / 'receipt.json').write_text(json.dumps(report, indent=2) + '\n')

    def run(command, directory, name, frontend=None):
        command = list(map(str, command))
        actual = ['timeout', '--verbose', '--signal=TERM', '--kill-after=10', '90', *command]
        if worker:
            actual = [*worker[:-1], '--label', 'runtime-services-' + name, '--', *actual]
        log = directory / (name + '.log')
        with log.open('w') as stream:
            process = subprocess.run(actual, cwd=directory, env=environment, stdout=stream, stderr=subprocess.STDOUT)
        tools = []
        for line in log.read_text(errors='replace').splitlines():
            try:
                tokens = shlex.split(line)
            except ValueError:
                continue
            if tokens and tokens[0].startswith('/') and Path(tokens[0]).name in expected:
                tool = Path(tokens[0]).resolve()
                tools.append(dict(tool=tool.name, path=str(tool), sha256=digest(tool)))
        report['calls'].append(dict(command=actual, returncode=process.returncode,
                                    log=str(log.relative_to(args.output)), actual_frontends=tools))
        save()
        assert process.returncode == 0, name + ': command failed; original log retained'
        assert all(Path(t['path']) == expected[t['tool']]
                   and t['sha256'] == report['input_hashes'][str(expected[t['tool']])] for t in tools), name + ': unexpected frontend'
        if frontend:
            assert any(t['tool'] == frontend for t in tools), name + ': actual frontend missing from verbose log'

    try:
        target = ['-march=ba2', '-mcpu=jn51xx', '-mredzone-size=4', '-fshort-enums', '-O2', '-std=gnu++17']
        for name, flags in [('native', ['-fno-lto']), ('slim-lto', ['-flto=1', '-fno-fat-lto-objects'])]:
            if args.variant and name not in args.variant:
                continue
            directory = args.output / name
            directory.mkdir()
            obj = directory / 'services.o'
            elf = directory / 'program.elf'
            run([compiler, '-v', *target, *flags, '-c', args.source, '-o', obj], directory, 'compile', 'cc1plus')
            run([compiler, '-v', *target, *flags, obj, args.wrapper, '-Wl,-wrap,exit', '-Wl,-wrap,_exit',
                 '-Wl,-wrap,main', '-Wl,-wrap,abort', '-Wl,-T,' + str(args.linker_script), '-lm', '-o', elf],
                directory, 'link', 'lto1' if name == 'slim-lto' else None)
            result = directory / 'result.json'
            run([args.model, '--profile', 'compiler', '--max-steps', '1000000', '--result', result, elf], directory, 'execute')
            state = json.loads(result.read_text())
            passed = state['status'] == 'exit' and state['exit_code'] == 0
            report['programs'].append(dict(name=name, passed=passed, elf_sha256=digest(elf),
                                           result_sha256=digest(result), result=state))
            save()
            assert passed, name + ': guest did not exit successfully'
            print(name, 'runtime services passed', flush=True)
        report['complete'] = True
    except (AssertionError, OSError) as error:
        report['failure'] = str(error)
        print(str(error), flush=True)
    report['finished_utc'] = datetime.datetime.now(datetime.timezone.utc).isoformat()
    save()
    return 0 if report['complete'] else 1


if __name__ == '__main__':
    raise SystemExit(main())

#!/usr/bin/env python3
"""Compare BA2 layouts and assemble/link mixed compiler ABI probes.

This checks static compatibility. It does not execute target instructions.
"""
from pathlib import Path
import argparse
import hashlib
import json
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--old', type=Path, required=True, help='Vendor toolchain prefix')
parser.add_argument('--new', type=Path, required=True, help='Modern toolchain prefix')
parser.add_argument('--output', type=Path, required=True)
args = parser.parse_args()
root = Path(__file__).resolve().parents[1]
output = args.output.resolve()
output.mkdir(parents=True, exist_ok=True)
sources = root / 'tests/abi'
flags = ['-march=ba2', '-mcpu=jn51xx', '-mredzone-size=4', '-fshort-enums',
         '-Wall', '-Wextra', '-Werror', '-fno-lto']
tools = args.old.resolve() / 'bin'
commands = []
results = {'target_execution': 'not performed', 'layouts': [], 'mixed_links': []}

def run(command, log):
    command = [str(item) for item in command]
    with log.open('w') as stream:
        result = subprocess.run(command, stdout=stream, stderr=subprocess.STDOUT)
    commands.append({'command': command, 'exit_code': result.returncode,
                     'log': log.name})
    (output / 'commands.json').write_text(json.dumps(commands, indent=2) + '\n')
    if result.returncode:
        raise SystemExit(f'{command[0]} failed; see {log}')

def extract(object_file, section, destination):
    run([tools / 'ba-elf-objcopy', '-O', 'binary', '-j', section,
         object_file, destination], destination.with_suffix('.log'))
    return destination.read_bytes()

for optimization in ('O0', 'Os', 'O2'):
    objects = {}
    for label, installation in [('old', args.old), ('new', args.new)]:
        compiler = installation.resolve() / 'bin/ba-elf-gcc'
        for fixture in ('abi-functions', 'abi-caller', 'abi-layout'):
            destination = output / f'{label}-{optimization}-{fixture}.o'
            run([compiler, *flags, '-' + optimization, '-std=gnu99', '-c',
                 sources / (fixture + '.c'), '-o', destination],
                destination.with_suffix('.compile.log'))
            objects[label, fixture] = destination
        run([tools / 'ba-elf-objdump', '-dr', objects[label, 'abi-functions']],
            output / f'{label}-{optimization}-functions.dis')
        run([tools / 'ba-elf-readelf', '-h', objects[label, 'abi-functions']],
            output / f'{label}-{optimization}-functions.elf-header')
    for section in ('.abi_layout', '.abi_bits'):
        blobs = {label: extract(objects[label, 'abi-layout'], section,
                 output / f'{label}-{optimization}{section}.bin')
                 for label in ('old', 'new')}
        if blobs['old'] != blobs['new']:
            raise SystemExit(f'{section} differs at {optimization}')
        results['layouts'].append({'optimization': optimization, 'section': section,
                'sha256': hashlib.sha256(blobs['new']).hexdigest()})
    for caller in ('old', 'new'):
        for callee in ('old', 'new'):
            destination = output / f'{optimization}-caller-{caller}-callee-{callee}.o'
            run([tools / 'ba-elf-ld', '-r', objects[caller, 'abi-caller'],
                 objects[callee, 'abi-functions'], '-o', destination],
                destination.with_suffix('.link.log'))
            results['mixed_links'].append({'optimization': optimization,
                                           'caller': caller, 'callee': callee})

for label, installation in [('old', args.old), ('new', args.new)]:
    destination = output / f'{label}-single-float.o'
    run([installation.resolve() / 'bin/ba-elf-gcc', *flags, '-Os',
         '-msingle-float', '-std=gnu99', '-c', sources / 'abi-layout.c',
         '-o', destination], destination.with_suffix('.compile.log'))
    extract(destination, '.abi_layout', output / f'{label}-single-float.bin')
if (output / 'old-single-float.bin').read_bytes() != (output / 'new-single-float.bin').read_bytes():
    raise SystemExit('Single-float layout differs')
results['single_float_layout'] = 'identical'
(output / 'results.json').write_text(json.dumps(results, indent=2) + '\n')
print(json.dumps(results, indent=2))

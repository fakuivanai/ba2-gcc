#!/usr/bin/env python3
"""Compare BA2 layouts and assemble/link mixed compiler ABI probes.

This checks static compatibility. It does not execute target instructions.
"""
from pathlib import Path
import argparse
import hashlib
import json
import re
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--old', type=Path, required=True, help='Vendor toolchain prefix')
parser.add_argument('--new', type=Path, required=True, help='Modern toolchain prefix')
parser.add_argument('--output', type=Path, required=True)
parser.add_argument('--sdk', type=Path, help='Prepared JN5169 SDK for layout checks')
parser.add_argument('--firmware', type=Path, help='Firmware source for its zcl_options.h')
args = parser.parse_args()
root = Path(__file__).resolve().parents[1]
output = args.output.resolve()
output.mkdir(parents=True, exist_ok=True)
sources = root / 'tests/abi'
flags = ['-march=ba2', '-mcpu=jn51xx', '-mredzone-size=4', '-fshort-enums',
         '-Wall', '-Wextra', '-Werror', '-fno-lto', '-save-temps=obj']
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

def check_instructions(assembly):
    text = assembly.read_text()
    instructions = '\n'.join(line.split('#', 1)[0] for line in text.splitlines()
                             if re.match(r'\s+b\.', line))
    if re.search(r'\br(?:1[6-9]|2[0-9]|3[01])\b', instructions):
        raise SystemExit(f'High register used by JN51xx code in {assembly}')
    # These instructions are disabled in the vendor jn51xx device definition.
    if re.search(r'\bb\.(?:divu?|modu?|mulhu?|addc|addic|subb|subbic)\b', instructions):
        raise SystemExit(f'Unsupported JN51xx instruction in {assembly}')

for optimization in ('O0', 'Os', 'O2'):
    objects = {}
    for label, installation in [('old', args.old), ('new', args.new)]:
        compiler = installation.resolve() / 'bin/ba-elf-gcc'
        for fixture in ('abi-functions', 'abi-caller', 'abi-layout', 'codegen'):
            destination = output / f'{label}-{optimization}-{fixture}.o'
            source = root / 'tests/codegen.c' if fixture == 'codegen' else sources / (fixture + '.c')
            run([compiler, *flags, '-' + optimization, '-std=gnu99', '-c',
                 source, '-o', destination],
                destination.with_suffix('.compile.log'))
            objects[label, fixture] = destination
            check_instructions(destination.with_suffix('.s'))
            if label == 'new' and fixture == 'codegen':
                assembly = destination.with_suffix('.s').read_text()
                if not re.search(r'\bb\.trap\s+0\b', assembly) or re.search(r'\babort\b', assembly):
                    raise SystemExit('The modern trap probe must use b.trap without abort')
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
if bool(args.sdk) != bool(args.firmware):
    raise SystemExit('--sdk and --firmware must be supplied together')
if args.sdk:
    sdk_flags = ['-DEMBEDDED', '-DPDM_NO_RTOS', '-DJENNIC_CHIP_FAMILY=JN516x',
        '-DJENNIC_CHIP_FAMILY_NAME=_JN516x', '-DJENNIC_CHIP=JN5169',
        '-DJN5169=5169', '-DJN516x=5160', '-DJENNIC_CHIP_NAME=_JN5169',
        '-DJENNIC_CHIP_FAMILY_JN516x', '-DJENNIC_MAC_MiniMacShim',
        '-DJENNIC_STACK_ZBPro', '-DZBPRO_DEVICE_TYPE_ZED', '-DOSEN_BOARD_PIR=0']
    for directory in sorted((args.sdk / 'Components').glob('*/Include')):
        sdk_flags.extend(['-isystem', str(directory.resolve())])
    for directory in ['src/common/include', 'src/osen/include', 'src/platform/include',
            'src/zigbee/include', 'boards/contact', 'src', 'src/core', 'src/platform']:
        sdk_flags.extend(['-I', str((args.firmware / directory).resolve())])
    for label, installation in [('old', args.old), ('new', args.new)]:
        destination = output / f'{label}-sdk-layout.o'
        run([installation.resolve() / 'bin/ba-elf-gcc', *flags, *sdk_flags,
             '-Os', '-std=gnu99', '-c', sources / 'sdk-layout.c', '-o', destination],
            destination.with_suffix('.compile.log'))
        extract(destination, '.sdk_layout', output / f'{label}-sdk-layout.bin')
    if (output / 'old-sdk-layout.bin').read_bytes() != (output / 'new-sdk-layout.bin').read_bytes():
        raise SystemExit('SDK layout differs')
    results['sdk_layout'] = 'identical'
(output / 'results.json').write_text(json.dumps(results, indent=2) + '\n')
print(json.dumps(results, indent=2))

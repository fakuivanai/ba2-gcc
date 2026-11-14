#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Check BA2 mergeable-section relaxation against independent address arithmetic.

Each case assembles unchanged input objects once, links them with the tested
linker and optionally the original linker, then executes the result. Expected
register values use a separate oracle symbol's final address plus host integer
arithmetic. They never use decoded instruction immediates as their oracle.

The cases exercise get_reloc_val and its _bfd_merged_section_offset contract.
Source: https://github.com/GravisZro/BA2-toolchain/blob/077e3c7483dd3af8f4f5a27af5700afdc5211348/binutils-2.22-ba-r33675.tar.xz
Members: bfd/elfxx-ba.c, bfd/merge.c and bfd/elf.c.
ELF32 format: https://refspecs.linuxfoundation.org/elf/gabi4+/contents.html
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import time


def sha256(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


class Elf:
    """Read symbols and RELA metadata from trusted BA2 assembler/linker output."""
    def __init__(self, path):
        self.data = Path(path).read_bytes()
        header = struct.unpack_from('>16sHHIIIIIHHHHHH', self.data)
        if header[0][:7] != b'\x7fELF\x01\x02\x01':
            raise ValueError('Expected big-endian ELF32')
        self.sections = [struct.unpack_from('>10I', self.data, header[6] + index * header[11])
            for index in range(header[12])]
        self.symbols = {}
        self.tables = {}
        for index, section in enumerate(self.sections):
            if section[1] != 2:
                continue
            names = self.contents(self.sections[section[6]])
            entries = []
            for offset in range(section[4], section[4] + section[5], section[9]):
                name, value, size, info, other, owner = struct.unpack_from('>IIIBBH', self.data, offset)
                end = names.find(b'\0', name)
                entry = dict(name=names[name:end].decode(), value=value, size=size,
                    binding=info >> 4, type=info & 15, section=owner)
                entries.append(entry)
                if entry['name']:
                    self.symbols[entry['name']] = entry
            self.tables[index] = entries

    def contents(self, section):
        return self.data[section[4]:section[4] + section[5]]

    def relocations(self):
        records = []
        for section in self.sections:
            if section[1] != 4:
                continue
            symbols = self.tables[section[6]]
            for offset in range(section[4], section[4] + section[5], section[9]):
                address, info, addend = struct.unpack_from('>IIi', self.data, offset)
                records.append(dict(offset=address, relocation_type=info & 255,
                    symbol=symbols[info >> 8], addend=addend))
        return records


class Leaves:
    def __init__(self, prefix, output, timeout):
        self.prefix = json.loads(prefix.read_text())
        if not isinstance(self.prefix, list) or not self.prefix or self.prefix[-1] != '--':
            raise ValueError('Worker prefix must be a JSON argv array ending in --')
        self.output = output
        self.timeout = timeout
        self.records = []

    def run(self, command, log):
        command = list(map(str, command))
        wrapped = [*self.prefix[:-1], '--label', 'merge-relax-regression', '--',
            'timeout', '--verbose', '--signal=TERM', '--kill-after=5', str(self.timeout), *command]
        started = time.monotonic()
        with log.open('wb') as stream:
            completed = subprocess.run(wrapped, stdout=stream, stderr=subprocess.STDOUT)
        record = dict(command=command, worker_command=wrapped, returncode=completed.returncode,
            elapsed_including_queue_seconds=time.monotonic() - started, log=str(log))
        self.records.append(record)
        with (self.output / 'commands.jsonl').open('a') as stream:
            stream.write(json.dumps(record) + '\n')
        return record


def scenarios():
    rows = []

    # Keep case settings explicit to prevent changed defaults from rerolling a
    # population. Ordinary locals have a nonzero input-section offset too.
    for name, options in [
        ('plain-local-negative', dict(merged=False)),
        ('plain-global-negative', dict(merged=False, kind='global')),
        ('merged-local-zero', dict(addend=0)),
        ('merged-local-positive', dict(addend=41)),
        ('merged-local-negative', dict()),
        ('merged-local-high-bit', dict(addend=0x7fffffff)),
        ('merged-global-negative', dict(kind='global')),
        ('merged-local-wrap32', dict(addend=64, initial=0xfffffff0)),
        ('plain-section-interior', dict(merged=False, kind='section', addend=3)),
        ('merged-section-start', dict(kind='section', addend=0)),
        ('merged-section-interior', dict(kind='section', addend=3)),
        ('merged-local-other-base', dict(image_base=0x90000)),
    ]:
        base = dict(merged=True, kind='local', addend=-0x100000,
            initial=0x1234, peer=None, reverse=False, image_base=0x80000)
        rows.append(dict(id=name, **(base | options)))
    for kind in ['local', 'section']:
        for peer in ['duplicate', 'suffix']:
            for reverse in [False, True]:
                name = f'merged-{kind}-{peer}-' + ('reverse' if reverse else 'forward')
                rows.append(dict(id=name, merged=True, kind=kind,
                    addend=3 if kind == 'section' else -0x100000,
                    initial=0x1234, peer=peer, reverse=reverse, image_base=0x80000))
    return rows


def assembly(case):
    section = '.rodata.str1.1' if case['merged'] else '.rodata.plain'
    directive = f'.section {section},"aMS",@progbits,1' if case['merged'] else f'.section {section},"a"'
    prefix = 'pad!'
    target = 'global_target' if case['kind'] == 'global' else 'local_target'
    if case['kind'] == 'section':
        expression = section + '+' + str(len(prefix) + 1 + case['addend'])
    else:
        expression = target + f'{case["addend"]:+d}'
    owner = [
        '.abi 3', '.text', '.global _start', '_start:',
        f'bw.ori r7,r0,{case["initial"]}', f'b.addi r8,r7,{expression}',
        'b.movi r3,0', 'b.nop 1', directive,
        f'.asciz "{prefix}"', '.global oracle_target', 'oracle_target:',
        ('.global ' if case['kind'] == 'global' else '.local ') + target,
        '.type ' + target + ',@object', target + ':', '.asciz "shared-tail"',
    ]
    peer = None
    if case['peer']:
        text = 'shared-tail' if case['peer'] == 'duplicate' else 'prefix-shared-tail'
        peer = '\n'.join(['.abi 3', directive, '.global oracle_peer', 'oracle_peer:', f'.asciz "{text}"']) + '\n'
    return '\n'.join(owner) + '\n', peer


def linker_script(base):
    return f'''ENTRY(_start)
MEMORY {{ flash (rx) : ORIGIN = {base:#x}, LENGTH = 0x00080000 }}
SECTIONS {{
  .text : {{ *(.text .text.*) }} > flash
  .rodata : {{ BYTE(0); . += 15; *(.rodata .rodata.*) }} > flash
  _heap_limit = 0x04004000;
  /DISCARD/ : {{ *(.comment) *(.note*) }}
}}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--vendor', type=Path, required=True)
    parser.add_argument('--linker', type=Path, required=True)
    parser.add_argument('--baseline-linker', type=Path)
    parser.add_argument('--simulator', type=Path, required=True)
    parser.add_argument('--worker-prefix', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--timeout', type=float, default=30)
    args = parser.parse_args()
    output = args.output.resolve()
    if output.exists() and any(output.iterdir()):
        raise ValueError('Use a fresh output directory to preserve earlier outcomes')
    output.mkdir(parents=True, exist_ok=True)
    leaves = Leaves(args.worker_prefix, output, args.timeout)
    assembler = (args.vendor / 'bin/ba-elf-as').resolve()
    simulator = args.simulator.resolve()
    linkers = {'patched': args.linker.resolve()}
    if args.baseline_linker:
        linkers['baseline'] = args.baseline_linker.resolve()
    identity = dict(generator_sha256=sha256(__file__), assembler_sha256=sha256(assembler),
        simulator_sha256=sha256(simulator), linkers={name: dict(path=str(path), sha256=sha256(path))
            for name, path in linkers.items()}, scenarios=scenarios())
    (output / 'generator.py').write_bytes(Path(__file__).read_bytes())
    (output / 'inputs.json').write_text(json.dumps(identity, indent=2) + '\n')
    records = []
    for case in identity['scenarios']:
        directory = output / case['id']
        directory.mkdir()
        owner, peer = assembly(case)
        objects = []
        for name, source in [('owner', owner), ('peer', peer)]:
            if source is None:
                continue
            path = directory / (name + '.S')
            path.write_text(source)
            obj = directory / (name + '.o')
            result = leaves.run([assembler, '-mba2', '-o', obj, path], directory / (name + '-assemble.log'))
            if result['returncode']:
                raise ValueError('Assembly failed: ' + str(result['log']))
            objects.append(obj)
        input_elf = Elf(objects[0])
        relocations = input_elf.relocations()
        if case['kind'] == 'section':
            assert any(row['symbol']['type'] == 3 for row in relocations), relocations
        elif case['kind'] == 'global':
            assert any(row['symbol']['name'] == 'global_target' and row['symbol']['binding'] == 1
                for row in relocations), relocations
        else:
            # GAS can turn an in-section local reference into STT_SECTION+A.
            # Keep its actual metadata rather than mistaking that for a local
            # non-section relocation. Large negative cases must retain one.
            target_section = input_elf.symbols['local_target']['section']
            assert any(row['symbol']['binding'] == 0 and row['symbol']['section'] == target_section
                for row in relocations), relocations
            if case['addend'] < 0:
                assert any(row['symbol']['name'] == 'local_target' and row['symbol']['type'] != 3
                    for row in relocations), relocations
        (directory / 'input-relocations.json').write_text(json.dumps(relocations, indent=2) + '\n')
        script = directory / 'link.ld'
        script.write_text(linker_script(case['image_base']))
        order = list(reversed(objects)) if case['reverse'] else objects
        for name, linker in linkers.items():
            run_dir = directory / name
            run_dir.mkdir()
            executable = run_dir / 'program.elf'
            linked = leaves.run([linker, '-mba2_elf', '-T', script, '-Map', run_dir / 'link.map',
                '-o', executable, *order], run_dir / 'link.log')
            row = dict(case=case['id'], linker=name, link=linked, objects={str(path): sha256(path)
                for path in objects}, passed=False)
            if linked['returncode'] == 0:
                symbols = Elf(executable).symbols
                oracle = symbols['oracle_target']['value']
                expected = (case['initial'] + oracle + case['addend']) & 0xffffffff
                row['expected'] = dict(oracle_address=oracle, initial_register=case['initial'],
                    arithmetic_addend=case['addend'], r8=expected)
                relation = True
                if case['peer']:
                    peer_address = symbols['oracle_peer']['value']
                    displacement = 0 if case['peer'] == 'duplicate' else len('prefix-')
                    relation = oracle == peer_address + displacement
                    row['merge_relation'] = dict(target=oracle, peer=peer_address,
                        expected_displacement=displacement, passed=relation)
                result_path = run_dir / 'result.json'
                executed = leaves.run([simulator, '--max-steps', '10000', '--result', result_path,
                    executable], run_dir / 'simulator.log')
                row['execution'] = executed
                row['elf_sha256'] = sha256(executable)
                if result_path.exists():
                    actual = json.loads(result_path.read_text())
                    row['actual'] = actual
                    row['passed'] = (executed['returncode'] == 0 and actual['status'] == 'exit'
                        and actual['exit_code'] == 0 and actual['registers'][8] == expected and relation)
            records.append(row)
            print(case['id'], name, 'PASS' if row['passed'] else 'FAIL', flush=True)
            (output / 'progress.json').write_text(json.dumps(records, indent=2) + '\n')
    counts = {name: dict(total=sum(row['linker'] == name for row in records),
        passed=sum(row['linker'] == name and row['passed'] for row in records)) for name in linkers}
    baseline_exposes = not args.baseline_linker or any(row['linker'] == 'baseline'
        and row['case'] == 'merged-local-negative' and not row['passed'] for row in records)
    passed = counts['patched']['passed'] == counts['patched']['total'] and baseline_exposes
    receipt = dict(passed=passed, counts=counts, baseline_exposes_regression=baseline_exposes,
        inputs=identity, results=records,
        qualification='Linker arithmetic and software-model execution, not silicon qualification.')
    (output / 'receipt.json').write_text(json.dumps(receipt, indent=2) + '\n')
    print(json.dumps(dict(passed=passed, counts=counts, baseline_exposes_regression=baseline_exposes)))
    return int(not passed)


if __name__ == '__main__':
    raise SystemExit(main())

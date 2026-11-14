#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Check independent final-symbol arithmetic and EH field preservation.

Original hand-written two-FDE fixture; no target execution is performed.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess


# ELF32 layouts follow include/elf/external.h in the pinned vendor archive.
class Elf:
    def __init__(self, path):
        self.data = path.read_bytes()
        assert self.data[:5] == b'\x7fELF\x01'
        self.order = '>' if self.data[5] == 2 else '<'
        h = struct.unpack_from(self.order+'16sHHIIIIIHHHHHH', self.data)
        self.sections = [struct.unpack_from(self.order+'10I', self.data, h[6]+h[11]*i) for i in range(h[12])]
        names = self.section(self.sections[h[13]])
        self.named = {names[s[0]:].split(b'\0')[0].decode(): s for s in self.sections}
        self.symbols = {}
        for s in self.sections:
            if s[1] == 2:
                strings = self.section(self.sections[s[6]])
                for offset in range(s[4], s[4]+s[5], s[9]):
                    name,value,_,_,_,_ = struct.unpack_from(self.order+'IIIBBH',self.data,offset)
                    self.symbols[strings[name:].split(b'\0')[0].decode()] = value

    def section(self, section):
        return self.data[section[4]:section[4]+section[5]]

    def word(self, data, offset):
        return struct.unpack_from(self.order+'I',data,offset)[0]

    def at(self, address):
        for section in self.sections:
            if section[3] <= address and address+4 <= section[3]+section[5] and section[1] == 1:
                return self.word(self.data, section[4]+address-section[3])
        raise ValueError('Unmapped field')


def inspect(path, linked=True):
    elf = Elf(path)
    data = elf.section(elf.named['.eh_frame'])
    offset = 0
    rows = []
    errors = []
    while offset+4 <= len(data):
        size = elf.word(data,offset)
        if size == 0:
            break
        assert size >= 4 and offset+4+size <= len(data)
        ident = elf.word(data,offset+4)
        if ident:
            pc, length = elf.word(data,offset+8), elf.word(data,offset+12)
            augmentation = data[offset+16]
            row = dict(offset=offset,pc=pc,range=length,augmentation_size=augmentation)
            if augmentation != 4:
                errors.append('augmentation size differs from CIE zL requirement')
            if linked:
                name = next((n for n in ['first','second'] if elf.symbols[n] == pc), None)
                if name is None:
                    errors.append('FDE PC differs from final function symbols')
                else:
                    row['function'] = name
                    if length != elf.symbols[name+'_end']-elf.symbols[name]:
                        errors.append(name+': address range differs from final symbols')
                    if elf.word(data,offset+17) != elf.symbols[name+'_lsda']:
                        errors.append(name+': LSDA pointer differs from final symbol')
                    index = offset+21
                    op = data[index]
                    if op & 0xc0 == 0x40:
                        advance = op & 0x3f
                    elif op == 4:
                        advance = elf.word(data,index+1)
                    else:
                        advance = -1
                    if advance != elf.symbols[name+'_cfa']-pc:
                        errors.append(name+': CFA advance differs from final symbols')
            rows.append(row)
        offset += 4+size
    assert rows
    if linked:
        ordinary = elf.at(elf.symbols['ordinary_diff'])
        expected = (elf.symbols['helper']-elf.symbols['first']) & 0xffffffff
        if ordinary != expected:
            errors.append('Ordinary non-EH DIFF relocation differs from final symbols')
    return dict(fdes=rows,errors=errors,valid=not errors)


parser = argparse.ArgumentParser(description=__doc__)
for name in ['assembler','baseline-linker','linker','worker-prefix','output']:
    parser.add_argument('--'+name,required=True,type=Path)
parser.add_argument('--fixture',type=Path,default=Path(__file__).resolve().parents[1] / 'tests/linker/eh-fields.S')
args = parser.parse_args()
for name in ['assembler', 'baseline_linker', 'linker', 'worker_prefix', 'output', 'fixture']:
    setattr(args, name, getattr(args, name).resolve())
args.output.mkdir(parents=True,exist_ok=False)
worker = json.loads(args.worker_prefix.read_text())
assert worker[-1]=='--'
sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
record = dict(recipe_sha256=sha(Path(__file__)),fixture_sha256=sha(args.fixture),target_execution=False,calls=[],cases=[])


def save():
    (args.output/'receipt.json').write_text(json.dumps(record,indent=2)+'\n')


def run(label, argv, cwd):
    command=[*worker[:-1],'--label','eh-fields-'+label,'--','timeout','--signal=TERM','--kill-after=5','60',*map(str,argv)]
    with (cwd/(label+'.log')).open('w') as log:
        result=subprocess.run(command,cwd=cwd,stdout=log,stderr=subprocess.STDOUT)
    record['calls'].append(dict(label=label,command=command,returncode=result.returncode))
    save()
    assert result.returncode==0,label


original=args.fixture.read_text()
begin = original.index('  .4byte first_fde_end-first_fde_body\n')
end = original.index('first_fde_end:\n')+len('first_fde_end:\n')
single = original[:begin]+original[end:]
for case,text,expect_bad in [('two-fde',original,True),('single-fde',single,False)]:
    directory=args.output/case;directory.mkdir()
    source=directory/'input.S';source.write_text(text)
    obj=directory/'input.o'
    run(case+'-assemble',[args.assembler,'-mba2','-o',obj,source],directory)
    prelink=inspect(obj,linked=False)
    assert prelink['valid']
    row=dict(case=case,object_sha256=sha(obj),prelink=prelink,links=[])
    for name,linker in [('baseline',args.baseline_linker),('fixed',args.linker),('fixed-repeat',args.linker)]:
        program=directory/(name+'.elf')
        run(case+'-'+name,[linker,'--relax','-Ttext','0x80000','-e','first',obj,'-o',program],directory)
        result=inspect(program)
        row['links'].append(dict(linker=name,sha256=sha(program),result=result))
        record['cases'].append(row) if name=='baseline' else None
        save()
        assert result['valid']==(not expect_bad if name=='baseline' else True),(case,name,result)
    assert row['links'][1]['sha256']==row['links'][2]['sha256']
record.update(complete=True,ordinary_diff_checked=True,repeated_links_byte_identical=True)
save()
print('Two-FDE corruption, positive control, fixed fields, ordinary DIFF and repeatability verified.')

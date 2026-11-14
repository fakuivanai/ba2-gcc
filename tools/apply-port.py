#!/usr/bin/env python3
"""Apply the maintained BA backend overlay to an extracted GCC source tree."""
from pathlib import Path
import argparse
import shutil

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('source', type=Path)
args = parser.parse_args()
root = Path(__file__).resolve().parents[1]
source = args.source.resolve()
if not (source / 'gcc/BASE-VER').read_text().startswith('15.3.0'):
    raise SystemExit('This port currently requires GCC 15.3.0')
def copy_changed(original, destination):
    original, destination = Path(original), Path(destination)
    if not destination.exists() or original.read_bytes() != destination.read_bytes():
        shutil.copy2(original, destination)
    return destination

for relative in ['gcc/config/ba', 'gcc/common/config/ba', 'libgcc/config/ba']:
    shutil.copytree(root / relative, source / relative, dirs_exist_ok=True,
                    copy_function=copy_changed)

def insert_before(relative, anchor, addition):
    path = source / relative
    text = path.read_text()
    if addition in text:
        return
    if anchor not in text:
        raise SystemExit(f'{relative}: missing integration anchor {anchor!r}')
    path.write_text(text.replace(anchor, addition + anchor, 1))

insert_before('gcc/config.gcc', 'bfin*-*)', 'ba-*-*)\n\textra_options="${extra_options} g.opt ba/ba-tables.opt"\n\t;;\n')
insert_before('gcc/config.gcc', 'bfin*-elf*)', 'ba-*-elf*)\n\ttm_file="${tm_file} elfos.h newlib-stdint.h ba/elf.h"\n\tuse_gcc_stdint=wrap\n\t;;\n')
insert_before('libgcc/config.host', 'bfin*-elf*)', 'ba-*-elf*)\n\ttmake_file="${tmake_file} ba/t-ba t-softfp-sfdf t-softfp-excl t-softfp"\n\textra_parts="crtbegin.o crtbeginS.o crtbeginT.o crtend.o crti.o crtn.o"\n\t;;\n')
path = source / 'config.sub'
text = path.read_text()
if not any(line.strip().startswith('| ba ') for line in text.splitlines()):
    path.write_text(text.replace('| bfin', '| ba | bfin', 1))

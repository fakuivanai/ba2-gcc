#!/usr/bin/env python3
"""Apply the maintained BA backend overlay to an extracted GCC source tree."""
from pathlib import Path
import argparse
import json
import re
import shutil

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('source', type=Path)
args = parser.parse_args()
root = Path(__file__).resolve().parents[1]
source = args.source.resolve()
required = json.loads((root / 'sources.json').read_text())['gcc']['version']
if (source / 'gcc/BASE-VER').read_text().strip() != required:
    raise SystemExit(f'This port requires GCC {required}, the version pinned in sources.json')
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

# The BA option layout has a separate pinned LTO minor version. Other target
# backends retain the GCC release's own default; the normal version check
# rejects both directions before any incompatible declarations or target flags
# are read. The major version is GCC's, so objects from another release are
# always rejected.
path = source / 'gcc/lto-streamer.h'
original = path.read_text()
text = original
include_anchor = '#include "plugin-api.h"\n'
include_addition = '#include "tm.h"\n'
if include_addition + include_anchor not in text:
    if include_anchor not in text:
        raise SystemExit('gcc/lto-streamer.h: missing plugin header integration anchor')
    text = text.replace(include_anchor, include_addition + include_anchor, 1)
if 'TARGET_LTO_MINOR_VERSION' not in text:
    default = re.search(r'^#define LTO_minor_version (\d+)\n', text, re.MULTILINE)
    if default is None:
        raise SystemExit('gcc/lto-streamer.h: missing LTO version integration anchor')
    text = text.replace(default.group(0),
                        '#ifdef TARGET_LTO_MINOR_VERSION\n'
                        '#define LTO_minor_version TARGET_LTO_MINOR_VERSION\n'
                        '#else\n'
                        + default.group(0) +
                        '#endif\n', 1)
if text != original:
    path.write_text(text)

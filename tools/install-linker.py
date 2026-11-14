#!/usr/bin/env python3
"""Install the repaired linker and record its identity in the isolated prefix."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('linker', type=Path)
parser.add_argument('installation', type=Path)
args = parser.parse_args()
repository = Path(__file__).resolve().parents[1]
installation = args.installation.resolve()
installation.mkdir(parents=True, exist_ok=True)
receipt = installation / '.ba2-linker.json'
previous = json.loads(receipt.read_text()) if receipt.exists() else None
destination = installation / 'bin/ba-elf-ld'
if destination.exists() or destination.is_symlink():
    if destination.is_symlink() or previous is None or (
        hashlib.sha256(destination.read_bytes()).hexdigest() != previous['binary_sha256']
    ):
        raise SystemExit('Use a fresh prefix; refusing to replace an unrelated linker')
aliases = [installation / 'bin/ba-elf-ld.bfd', installation / 'ba-elf/bin/ld',
           installation / 'ba-elf/bin/ld.bfd']
for path in aliases:
    if path.exists() or path.is_symlink():
        if not path.is_symlink() or path.resolve() != destination.resolve():
            raise SystemExit('Refusing to replace an unrelated tool: ' + str(path))
destination.parent.mkdir(parents=True, exist_ok=True)
shutil.copyfile(args.linker, destination)
destination.chmod(0o755)
for path in aliases:
    path.parent.mkdir(parents=True, exist_ok=True)
    if not path.is_symlink():
        path.symlink_to(destination)
specification = json.loads((repository / 'sources.json').read_text())['binutils_origin']
record = dict(source=specification,
    patch_sha256=hashlib.sha256((repository / 'patches/binutils-merge-relax.patch').read_bytes()).hexdigest(),
    binary_sha256=hashlib.sha256(destination.read_bytes()).hexdigest())
receipt.write_text(json.dumps(record, indent=2) + '\n')
print('Installed the pinned linker with corrected merge-section relaxation')

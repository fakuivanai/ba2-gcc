#!/usr/bin/env python3
"""Combine unchanged vendor tools/libraries with the repaired linker."""
import argparse
import hashlib
import json
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('vendor', type=Path)
parser.add_argument('installation', type=Path)
parser.add_argument('output', type=Path)
args = parser.parse_args()
vendor = args.vendor.resolve()
installation = args.installation.resolve()
output = args.output.resolve()
linker = installation / 'bin/ba-elf-ld'
if not linker.is_file() or not (installation / '.ba2-linker.json').is_file():
    raise SystemExit('Build the repaired linker before creating the vendor overlay')
record = json.loads((installation / '.ba2-linker.json').read_text())
if hashlib.sha256(linker.read_bytes()).hexdigest() != record['binary_sha256']:
    raise SystemExit('The repaired linker differs from its installation receipt')
if output in {vendor, installation} or vendor in output.parents or installation in output.parents:
    raise SystemExit('The vendor overlay must be separate from both input prefixes')

def link(source, destination):
    source = source.resolve()
    if destination.exists() or destination.is_symlink():
        if destination.is_symlink() and destination.resolve() == source:
            return
        raise SystemExit('Refusing to overwrite ' + str(destination))
    destination.symlink_to(source)

output.mkdir(parents=True, exist_ok=True)
for source in vendor.iterdir():
    if source.name not in {'bin', 'ba-elf'}:
        link(source, output / source.name)
for source in (vendor / 'ba-elf').iterdir():
    (output / 'ba-elf').mkdir(exist_ok=True)
    if source.name != 'bin':
        link(source, output / 'ba-elf' / source.name)
for relative in ['bin', 'ba-elf/bin']:
    destination = output / relative
    destination.mkdir(parents=True, exist_ok=True)
    for source in (vendor / relative).iterdir():
        repaired = source.name in {'ld', 'ld.bfd', 'ba-elf-ld', 'ba-elf-ld.bfd'}
        link(linker if repaired else source, destination / source.name)
    names = ['ba-elf-ld', 'ba-elf-ld.bfd'] if relative == 'bin' else ['ld', 'ld.bfd']
    for name in names:
        link(linker, destination / name)
print('Prepared vendor tools with the repaired linker')

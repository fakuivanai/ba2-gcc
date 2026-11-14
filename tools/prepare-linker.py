#!/usr/bin/env python3
"""Verify pinned vendor binutils source and apply the two relaxation fixes."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import urllib.request

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('directory', type=Path)
parser.add_argument('--archive', type=Path)
args = parser.parse_args()
repository = Path(__file__).resolve().parents[1]
directory = args.directory.resolve()
if directory == repository or repository in directory.parents:
    raise SystemExit('Linker source and build products must stay outside the repository')
specification = json.loads((repository / 'sources.json').read_text())['binutils_origin']
directory.mkdir(parents=True, exist_ok=True)
archive = args.archive or directory / specification['archive']
if not archive.exists():
    urllib.request.urlretrieve(specification['url'], archive)
with archive.open('rb') as stream:
    actual = hashlib.file_digest(stream, 'sha256').hexdigest()
if actual != specification['sha256']:
    raise SystemExit('Unexpected vendor binutils archive hash: ' + actual)
source = directory / specification['source_directory']
if not source.exists():
    subprocess.run(['tar', '-xf', str(archive.resolve()), '-C', str(directory)], check=True)
target = source / 'bfd/elfxx-ba.c'
header = source / 'bfd/elfxx-ba.h'
def source_pair():
    return tuple(hashlib.sha256(path.read_bytes()).hexdigest() for path in [target, header])

original = (specification['relaxation_source_sha256'], specification['relaxation_header_sha256'])
merged = (specification['merge_patched_relaxation_source_sha256'], original[1])
corrected = (specification['patched_relaxation_source_sha256'], specification['patched_relaxation_header_sha256'])
if source_pair() not in [original, merged, corrected]:
    raise SystemExit('Refusing to patch unexpected bfd/elfxx-ba.c or bfd/elfxx-ba.h')
for filename, key, before, after in [
    ('binutils-merge-relax.patch', 'merge_patch_sha256', original, merged),
    ('binutils-eh-frame-relax.patch', 'eh_frame_patch_sha256', merged, corrected),
]:
    patch = repository / 'patches' / filename
    if hashlib.sha256(patch.read_bytes()).hexdigest() != specification[key]:
        raise SystemExit('Unexpected linker patch hash: ' + filename)
    if source_pair() == before:
        subprocess.run(['patch', '--dry-run', '--batch', '-p1', '-i', str(patch)], cwd=source, check=True)
        subprocess.run(['patch', '--batch', '-p1', '-i', str(patch)], cwd=source, check=True)
        if source_pair() != after:
            raise SystemExit('Patched linker source/header pair has an unexpected hash')
if source_pair() != corrected:
    raise SystemExit('Linker source is not at the complete pinned correction')
print(source)

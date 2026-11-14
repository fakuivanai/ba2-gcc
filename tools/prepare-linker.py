#!/usr/bin/env python3
"""Verify the pinned vendor binutils source and apply the merge-relaxation fix."""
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
patch = repository / 'patches/binutils-merge-relax.patch'
target = source / 'bfd/elfxx-ba.c'
actual = hashlib.sha256(target.read_bytes()).hexdigest()
if actual == specification['relaxation_source_sha256']:
    subprocess.run(['patch', '--batch', '-p1', '-i', str(patch)], cwd=source, check=True)
elif actual != specification['patched_relaxation_source_sha256']:
    raise SystemExit('Refusing to patch an unexpected bfd/elfxx-ba.c')
if hashlib.sha256(target.read_bytes()).hexdigest() != specification['patched_relaxation_source_sha256']:
    raise SystemExit('Patched linker source has an unexpected hash')
print(source)

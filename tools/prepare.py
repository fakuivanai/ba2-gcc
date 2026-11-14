#!/usr/bin/env python3
"""Fetch, verify and prepare the pinned GCC source outside this repository."""
from pathlib import Path
import argparse
import hashlib
import json
import subprocess
import urllib.request

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('directory', type=Path)
parser.add_argument('--archive', type=Path, help='Use an existing GCC archive')
args = parser.parse_args()
root = Path(__file__).resolve().parents[1]
directory = args.directory.resolve()
if directory == root or root in directory.parents:
    raise SystemExit('GCC downloads and builds must stay outside this repository')
directory.mkdir(parents=True, exist_ok=True)
specification = json.loads((root / 'sources.json').read_text())['gcc']
archive = args.archive or directory / f'gcc-{specification["version"]}.tar.xz'
if not archive.exists():
    urllib.request.urlretrieve(specification['url'], archive)
with archive.open('rb') as stream:
    actual = hashlib.file_digest(stream, 'sha256').hexdigest()
if actual != specification['sha256']:
    raise SystemExit(f'Unexpected GCC archive SHA256: {actual}')
source = directory / f'gcc-{specification["version"]}'
if not source.exists():
    subprocess.run(['tar', '-xf', str(archive.resolve()), '-C', str(directory)], check=True)
subprocess.run(['python3', str(root / 'tools/apply-port.py'), str(source)], check=True)
print(source)

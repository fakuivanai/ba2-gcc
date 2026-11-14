#!/usr/bin/env python3
"""Export a firmware revision and its locally available submodule pins."""
from pathlib import Path
import argparse
import json
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('repository', type=Path)
parser.add_argument('revision')
parser.add_argument('output', type=Path)
args = parser.parse_args()
output = args.output.resolve()
if output.exists():
    raise SystemExit('Snapshot destination must not exist')
receipts = []

def export(repository, revision, destination, relative):
    revision = subprocess.check_output(['git', '-C', str(repository),
            'rev-parse', revision + '^{commit}'], text=True).strip()
    destination.mkdir(parents=True)
    archive = subprocess.Popen(['git', '-C', str(repository), 'archive',
                                '--format=tar', revision], stdout=subprocess.PIPE)
    extracted = subprocess.run(['tar', '-x', '-C', str(destination)], stdin=archive.stdout)
    archive.stdout.close()
    if archive.wait() or extracted.returncode:
        raise SystemExit('Git archive extraction failed')
    receipts.append({'path': relative, 'revision': revision})
    tree = subprocess.check_output(['git', '-C', str(repository), 'ls-tree', '-rz', revision])
    for entry in tree.split(b'\0'):
        if not entry:
            continue
        metadata, path = entry.split(b'\t', 1)
        mode, kind, commit = metadata.decode().split()
        if mode == '160000':
            path = path.decode()
            nested_destination = destination / path
            # git archive may create an empty directory for a submodule.
            if nested_destination.exists():
                nested_destination.rmdir()
            export(repository / path, commit, nested_destination,
                   str(Path(relative) / path))

export(args.repository.resolve(), args.revision, output, '.')
(output.parent / (output.name + '-inputs.json')).write_text(json.dumps(receipts, indent=2) + '\n')
print(output)

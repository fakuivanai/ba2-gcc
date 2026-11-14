#!/usr/bin/env bash
set -euo pipefail
if [ "$#" -ne 3 ]; then
    echo "usage: $0 BINUTILS_SOURCE BUILD_DIRECTORY INSTALL_PREFIX" >&2
    exit 2
fi
repository=$(cd "$(dirname "$0")/.." && pwd)
source_directory=$(realpath "$1")
build_directory=$(realpath -m "$2")
install_prefix=$(realpath -m "$3")
mkdir -p "$build_directory"
python3 - "$repository" "$source_directory" "$build_directory" "$install_prefix" <<'PY'
import hashlib
import json
from pathlib import Path
import sys
repository, source, build, installation = map(Path, sys.argv[1:])
specification = json.loads((repository / 'sources.json').read_text())['binutils_origin']
actual = hashlib.sha256((source / 'bfd/elfxx-ba.c').read_bytes()).hexdigest()
header = hashlib.sha256((source / 'bfd/elfxx-ba.h').read_bytes()).hexdigest()
if (actual != specification['patched_relaxation_source_sha256']
    or header != specification['patched_relaxation_header_sha256']):
    raise SystemExit('Prepare the pinned, patched linker source before building it')
configuration = dict(source=str(source), installation=str(installation),
    cflags='-O1 -g0 -std=gnu89', target='ba-elf')
receipt = build / 'ba2-linker-build.json'
if (build / 'Makefile').exists() and (
    not receipt.exists() or json.loads(receipt.read_text()) != configuration
):
    raise SystemExit('Use a fresh linker build directory when configure inputs change')
receipt.write_text(json.dumps(configuration, indent=2) + '\n')
PY
cd "$build_directory"
if [ ! -f Makefile ]; then
    CFLAGS='-O1 -g0 -std=gnu89' CXXFLAGS='-O1 -g0' \
        "$source_directory/configure" --target=ba-elf --disable-nls --disable-werror \
        --prefix="$install_prefix"
fi
nice -n 10 make -j"${BA2_BUILD_JOBS:-2}" all-ld
python3 "$repository/tools/install-linker.py" "$build_directory/ld/ld-new" "$install_prefix"

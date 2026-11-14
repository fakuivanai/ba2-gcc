#!/usr/bin/env bash
set -euo pipefail
if [ "$#" -lt 4 ]; then
    echo "usage: $0 GCC_SOURCE BUILD_DIRECTORY INSTALL_PREFIX VENDOR_TOOLCHAIN [CONFIGURE_OPTION...]" >&2
    exit 2
fi
source_directory=$(realpath "$1")
build_directory=$(realpath -m "$2")
install_prefix=$(realpath -m "$3")
vendor_toolchain=$(realpath "$4")
assembler=$(realpath "$vendor_toolchain/bin/ba-elf-as")
linker=$(realpath "$vendor_toolchain/bin/ba-elf-ld")
shift 4
mkdir -p "$build_directory"
cd "$build_directory"
if [ -f Makefile ]; then
    python3 - "$build_directory" "$linker" <<'PY'
from pathlib import Path
import re
import shlex
import subprocess
import sys
build = Path(sys.argv[1])
expected = Path(sys.argv[2]).resolve()
header = build / 'gcc/auto-host.h'
if header.exists():
    match = re.search(r'^#define DEFAULT_LINKER "([^"]+)"$', header.read_text(), re.M)
    configured = match.group(1) if match else None
else:
    flags = shlex.split(subprocess.check_output([str(build / 'config.status'), '--config'], text=True))
    configured = next((flag.split('=', 1)[1] for flag in reversed(flags)
        if flag.startswith('--with-ld=')), None)
if configured is None or Path(configured).resolve() != expected:
    raise SystemExit('The GCC build directory binds another linker; use a fresh build directory')
PY
else
    "$source_directory/configure" \
        --target=ba-elf --prefix="$install_prefix" \
        --enable-languages=c,c++ --disable-bootstrap --disable-multilib \
        --disable-nls --disable-shared --disable-threads --without-headers \
        --disable-libstdcxx --disable-libssp --disable-libgomp \
        --disable-libquadmath --disable-libatomic --disable-libsanitizer \
        --without-isl --without-zstd --enable-checking=assert \
        --with-gnu-as --with-gnu-ld \
        --with-as="$assembler" \
        --with-ld="$linker" \
        "$@"
fi
nice -n 10 make -j"${BA2_BUILD_JOBS:-2}" all-gcc

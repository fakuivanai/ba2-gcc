#!/usr/bin/env bash
set -euo pipefail
if [ "$#" -ne 2 ]; then
    echo "usage: $0 INSTALL_PREFIX OUTPUT_DIRECTORY" >&2
    exit 2
fi
repository=$(cd "$(dirname "$0")/.." && pwd)
installation=$(realpath "$1")
output=$(realpath -m "$2")
mkdir -p "$output"
compiler="$installation/bin/ba-elf-gcc"
flags=(-march=ba2 -mcpu=jn51xx -mredzone-size=4 -Os)
"$compiler" "${flags[@]}" -flto -fuse-linker-plugin -fno-fat-lto-objects \
    -c "$repository/tests/lto-value.c" -o "$output/lto-value.o"
# Both archive members must be indexed and extracted by the plugin bridge.
"$compiler" "${flags[@]}" -fno-lto -Dlto_archive_value=native_archive_value \
    -c "$repository/tests/lto-value.c" -o "$output/native-value.o"
"$installation/bin/ba-elf-gcc-ar" rcs "$output/lto-library.a" \
    "$output/lto-value.o" "$output/native-value.o"
"$installation/bin/ba-elf-gcc-ranlib" "$output/lto-library.a"
"$installation/bin/ba-elf-gcc-nm" "$output/lto-library.a" > "$output/lto-symbols.txt"
"$compiler" "${flags[@]}" -c "$repository/tests/lto-caller.c" -o "$output/lto-caller.o"
"$compiler" "${flags[@]}" -nostdlib -flto -fuse-linker-plugin -Wl,-e,lto_entry \
    "$output/lto-caller.o" "$output/lto-library.a" -o "$output/lto-archive.elf"
echo 'Mixed native/LTO archive extraction and link passed; target execution not performed'

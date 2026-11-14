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
shift 4
mkdir -p "$build_directory"
cd "$build_directory"
if [ ! -f Makefile ]; then
    "$source_directory/configure" \
        --target=ba-elf --prefix="$install_prefix" \
        --enable-languages=c,c++ --disable-bootstrap --disable-multilib \
        --disable-nls --disable-shared --disable-threads --without-headers \
        --disable-libstdcxx --disable-libssp --disable-libgomp \
        --disable-libquadmath --disable-libatomic --disable-libsanitizer \
        --without-isl --without-zstd --enable-checking=assert \
        --with-gnu-as --with-gnu-ld \
        --with-as="$vendor_toolchain/bin/ba-elf-as" \
        --with-ld="$vendor_toolchain/bin/ba-elf-ld" \
        "$@"
fi
nice -n 10 make -j"${BA2_BUILD_JOBS:-2}" all-gcc

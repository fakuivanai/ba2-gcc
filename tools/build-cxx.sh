#!/usr/bin/env bash
set -euo pipefail
if [ "$#" -ne 3 ]; then
    echo "usage: $0 GCC_SOURCE BUILD_DIRECTORY INSTALL_PREFIX" >&2
    exit 2
fi
source_directory=$(realpath "$1")
build_directory=$(realpath -m "$2")
install_prefix=$(realpath "$3")
host_machine=$(gcc -dumpmachine)
gcc_version=$(cat "$source_directory/gcc/BASE-VER")
mkdir -p "$build_directory"
cd "$build_directory"
export PATH="$install_prefix/bin:$PATH"
if [ ! -f Makefile ]; then
    CC="$install_prefix/bin/ba-elf-gcc" \
    CXX="$install_prefix/bin/ba-elf-g++" \
    CFLAGS='-Os -g0 -march=ba2 -mcpu=jn51xx -mredzone-size=4' \
    CXXFLAGS='-Os -g0 -march=ba2 -mcpu=jn51xx -mredzone-size=4' \
    "$source_directory/libstdc++-v3/configure" \
        --host=ba-elf --target=ba-elf --build="$host_machine" \
        --with-target-subdir=ba-elf --prefix="$install_prefix" \
        --libdir="$install_prefix/ba-elf/lib" \
        --with-gxx-include-dir="$install_prefix/ba-elf/include/c++/$gcc_version" \
        --disable-multilib --disable-hosted-libstdcxx --disable-shared \
        --disable-nls --disable-libstdcxx-pch --disable-libstdcxx-threads \
        --disable-libstdcxx-backtrace --with-newlib
fi
nice -n 10 make -j"${BA2_BUILD_JOBS:-2}"
nice -n 10 make -j"${BA2_BUILD_JOBS:-2}" install

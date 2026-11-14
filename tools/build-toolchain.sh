#!/usr/bin/env bash
set -euo pipefail
if [ "$#" -lt 4 ]; then
    echo "usage: $0 GCC_SOURCE BUILD_ROOT INSTALL_PREFIX VENDOR_TOOLCHAIN [CONFIGURE_OPTION...]" >&2
    exit 2
fi
repository=$(cd "$(dirname "$0")/.." && pwd)
source_directory=$(realpath "$1")
build_directory=$(realpath -m "$2")
install_prefix=$(realpath -m "$3")
vendor_toolchain=$(realpath "$4")
shift 4
python3 "$repository/tools/apply-port.py" "$source_directory"
python3 "$repository/tools/prepare-linker.py" "$build_directory/linker-sources"
bash "$repository/tools/build-linker.sh" \
    "$build_directory/linker-sources/binutils-2.22-ba-r33675" \
    "$build_directory/linker" "$install_prefix"
python3 "$repository/tools/create-vendor-overlay.py" "$vendor_toolchain" \
    "$install_prefix" "$build_directory/vendor-tools"
vendor_toolchain="$build_directory/vendor-tools"
bash "$repository/tools/build-gcc.sh" "$source_directory" "$build_directory/gcc" \
    "$install_prefix" "$vendor_toolchain" "$@"
python3 "$repository/tools/attach-vendor.py" "$vendor_toolchain" "$install_prefix"
export PATH="$install_prefix/bin:$PATH"
bash "$repository/tools/build-runtime.sh" "$build_directory/gcc"
bash "$repository/tools/build-cxx.sh" "$source_directory" "$build_directory/libstdcxx" "$install_prefix"
python3 "$repository/tools/check-abi.py" --old "$vendor_toolchain" \
    --new "$install_prefix" --output "$build_directory/abi"
for fixture in modern modern-library; do
    standard=c++20
    if [ "$fixture" = modern-library ]; then
        standard=c++23
    fi
    "$install_prefix/bin/ba-elf-g++" -march=ba2 -mcpu=jn51xx -mredzone-size=4 \
        -Os -std="$standard" -ffreestanding -fno-exceptions -fno-rtti \
        -Wall -Wextra -Werror -c "$repository/tests/$fixture.cpp" \
        -o "$build_directory/abi/$fixture.o"
done
bash "$repository/tools/check-lto.sh" "$install_prefix" "$build_directory/abi/lto"

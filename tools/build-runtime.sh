#!/usr/bin/env bash
set -euo pipefail
if [ "$#" -ne 1 ]; then
    echo "usage: $0 GCC_BUILD_DIRECTORY" >&2
    exit 2
fi
# This single runtime variant is specifically for the JN51xx register ABI.
# The C library attached by attach-vendor.py has the same restriction.
nice -n 10 make -C "$1" -j"${BA2_BUILD_JOBS:-2}" \
    CFLAGS_FOR_TARGET='-Os -g0 -march=ba2 -mcpu=jn51xx -mredzone-size=4' \
    all-target-libgcc
nice -n 10 make -C "$1" -j"${BA2_BUILD_JOBS:-2}" install-gcc install-target-libgcc

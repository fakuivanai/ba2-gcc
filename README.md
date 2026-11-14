# BA2 GCC port

This repository ports the vendor Beyond Architecture backend to GCC 15.3,
with NXP JN5169 firmware and existing SDK ABI compatibility as the first target.
It maintains the target sources as an overlay, plus pinned inputs and build and
qualification commands. See `PROVENANCE.md` for the source and license history.

The port is under development. A successful compiler or firmware build does not
qualify a compiler for deployed devices. Qualification includes data layout,
calling conventions, generated instructions, mixed vendor objects and target
execution. Record each result and its limits separately.

## Build

Supply a host GCC build environment with GNU Make, Python 3.11 or later, GNU
binutils, GMP, MPFR, MPC, zlib, flex, bison and texinfo. Set `BUILD_ROOT` to a
directory outside this repository, and `VENDOR_TOOLCHAIN` to the existing
BA2 toolchain installation. Source and build products are disposable.

```sh
python3 tools/prepare.py "$BUILD_ROOT/sources"
bash tools/build-gcc.sh "$BUILD_ROOT/sources/gcc-15.3.0" \
    "$BUILD_ROOT/build" "$BUILD_ROOT/install" "$VENDOR_TOOLCHAIN"
```

The build uses two jobs at nice 10 by default. `BA2_BUILD_JOBS` changes the job
count. Extra arguments after the four required paths go to GCC's configure,
for example `--with-gmp-include=...` and `--with-gmp-lib=...` for split library
installations. `CFLAGS` and `CXXFLAGS` control the host compiler build.

The initial build targets the C and C++ compilers and uses the vendor assembler
and linker. The SDK, C library and Zigbee archives remain separate inputs.
Use the firmware's complete BA2 flags, including `-mcpu=jn51xx`, ABI3, its
four-byte red zone and `-fshort-enums`. Generic BA2 and JN51xx runtime library
register conventions differ; do not substitute a generic runtime library for
the JN51xx one.

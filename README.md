# BA2 GCC port

This repository ports the vendor Beyond Architecture backend to GCC 16.2,
with NXP JN5169 firmware and existing SDK ABI compatibility as the first target.
The GCC release is pinned in `sources.json`; the tools read it from there.
Qualification records below that name GCC 15.3 describe the earlier pin.
It maintains the target sources as an overlay, plus pinned inputs and build and
qualification commands. See `PROVENANCE.md` for the source and license history.

The port is under development. A successful compiler or firmware build does not
qualify a compiler for deployed devices. Qualification includes data layout,
calling conventions, generated instructions, mixed vendor objects and target
execution. Record each result and its limits separately.

## Build

Supply a host GCC build environment with GNU Make, Python 3.11 or later, GNU
binutils with plugin-capable GNU ar/nm/ranlib, patch, GMP, MPFR, MPC, zlib, flex,
bison and texinfo. Set `BUILD_ROOT` to a directory outside this repository,
and `VENDOR_TOOLCHAIN` to the existing BA2 toolchain installation. Source and
build products are disposable. Start with fresh source and build directories
when changing the installation prefix or configure inputs; an existing
Makefile retains its original configuration.

```sh
python3 tools/prepare.py "$BUILD_ROOT/sources"
bash tools/build-toolchain.sh "$BUILD_ROOT/sources/gcc-16.2.0" \
    "$BUILD_ROOT/build" "$BUILD_ROOT/install" "$VENDOR_TOOLCHAIN"
```

In a Nix shell, the compiler wrapper's format hardening turns a format warning
in GCC 16's own libcpp into an error. Remove `format` from
`NIX_HARDENING_ENABLE` for this build. While building libstdc++, GCC 16 tries
to precompile the C++ `std` module. That needs hosted headers, so the
freestanding build reports `Cannot compile std module` and continues without
it, which is expected.

The build uses two jobs at nice 10 by default. `BA2_BUILD_JOBS` changes the job
count. Extra arguments after the four required paths go to GCC's configure,
for example `--with-gmp-include=...` and `--with-gmp-lib=...` for split library
installations. `CFLAGS` and `CXXFLAGS` control the host compiler build.

The complete command builds and installs the C and C++ compilers, a JN51xx
GCC runtime, and matching freestanding C++ headers, libstdc++ and libsupc++.
It also downloads the pinned vendor binutils source and builds its linker with
the merge-section correction in `patches/binutils-merge-relax.patch` and the
exception-frame correction in `patches/binutils-eh-frame-relax.patch`.
The linker is installed before GCC configure, so the compiler binds the repaired
executable. An existing GCC build that binds a different linker is refused.
Use fresh build and installation directories when upgrading from the earlier
recipe. `prepare-linker.py --archive` can prepare the linker source from an
already downloaded, hash-verified archive.

The recipe attaches the unchanged vendor assembler and JN51xx C library. The vendor
installation mixes C and old C++ headers in one folder; the attachment script
filters it to the C headers so old C++ headers do not enter the search path.
The vendor archive/symbol utilities do not support plugins. Small installed
bridges retain their ordinary behavior and use plugin-capable host GNU
ar/nm/ranlib when a GCC wrapper explicitly supplies its matching plugin.
The vendor assembler, object reader and disassembler remain in use.
The command finishes by assembling layout and instruction probes, linking both
old/new caller/callee directions, checking mixed native/slim LTO archive
extraction and compiling C++20 and C++23 library probes.

The SDK and Zigbee archives remain separate inputs.
Use the firmware's complete BA2 flags, including `-mcpu=jn51xx`, ABI3, its
four-byte red zone and `-fshort-enums`. Generic BA2 and JN51xx runtime library
register conventions differ; do not substitute a generic runtime library for
the JN51xx one.

## Linker correction

The vendor linker's relaxation pass counted the output-section address twice
for local symbols in merged string sections. A large negative symbolic addend
could therefore appear to fit a short instruction during relaxation, then fail
the final relocation with `R_BA_16`. The correction computes the merged relative
offset first, then adds its resulting section address once. Section-symbol
addends are included in the merge lookup and compensated before the common
relocation modifier applies them.

The regression assembles each input once and compares original and repaired
linkers against host integer expectations and the separate BA2 execution model:

```sh
python3 tools/check-merge-relax.py --vendor "$VENDOR_TOOLCHAIN" \
    --baseline-linker "$VENDOR_TOOLCHAIN/bin/ba-elf-ld" \
    --linker "$BUILD_ROOT/install/bin/ba-elf-ld" --simulator "$SIMULATOR" \
    --worker-prefix "$WORKER_PREFIX_JSON" --output "$BUILD_ROOT/linker-checks"
```

The shared worker prefix belongs to the simulator's compiler-test campaigns.
It is a JSON argument array for a worker wrapper ending in `--`. These checks
execute small software-model programs, without peripheral or hardware access.

The vendor linker also kept synthetic exception-frame address-range fields at
their original offsets while preceding call-frame instructions shrank. A later
range write could overwrite the next FDE's augmentation length and corrupt
exception unwinding. The second patch records each field's fragment and offset,
then writes at its final location. It leaves ordinary DIFF relocations unchanged.
The source preparation verifies both C/header hashes and applies the two patches
in order. It accepts original, first-patch-only or fully corrected inputs and
refuses other source combinations.

```sh
python3 tools/check-eh-frame-relax.py \
    --assembler "$VENDOR_TOOLCHAIN/bin/ba-elf-as" \
    --baseline-linker "$VENDOR_TOOLCHAIN/bin/ba-elf-ld" \
    --linker "$BUILD_ROOT/install/bin/ba-elf-ld" \
    --worker-prefix "$WORKER_PREFIX_JSON" --output "$BUILD_ROOT/eh-field-checks"
```

The two-FDE fixture checks valid pre-link data, the original corruption, corrected
final ranges, LSDA pointers, CFA advances, an ordinary DIFF value and repeatable
links. It runs no target code. The separate runtime controls exercise actual
exception unwinding in the software model.

## Optional atomics and LTO compatibility

`-mhard-atomics` enables the optional word CAS and atomic-add instructions.
Generic ba21/ba22/ba25 configurations retain their enabled defaults. The JN51xx
development configuration defaults to `-mno-hard-atomics`. A bounded JN5169
probe faulted on its first CAS instruction. A separate bounded atomic-add probe
also faulted with illegal-instruction cause 7. Both observations concern one
JN5169 runtime environment. The default-off policy does not establish capability
for every device in the family. Explicit opt-in remains available.

With the gate off, CAS/add/exchange RMW operations use real software helper
references. This installation has no software provider for those word RMW
helpers, so such programs fail to link. Ordinary aligned atomic loads/stores
can still use ordinary instructions. The matching single-threaded C++ runtime
uses its existing non-atomic handler and exception-refcount paths. Rebuild
libgcc, CRT objects, C++ archives and headers with the new compiler.

The new target option changes the serialized target-flag layout. BA LTO uses
minor format 2 on the pinned GCC release, so 16.2 here; GCC 15 inputs used 15.2,
and older BA GCC 15 inputs 15.1. Cross-version links are rejected in both
directions before decoding incompatible options/constants.
Rebuild all earlier modern GCC 15 slim/fat objects and archives, caches and
application LTO inputs. Native old SDK objects retain the explicit native-only
boundary described below. Other GCC targets retain their upstream LTO version.
Use fresh compiler source, host build, runtime build and installation directories
for this change.

```sh
python3 tools/check-target-capabilities.py \
    --new "$BUILD_ROOT/install" --previous "$PREVIOUS_GCC15_PREFIX" \
    --tools "$VENDOR_TOOLCHAIN/bin" --worker-prefix "$WORKER_PREFIX_JSON" \
    --output "$BUILD_ROOT/capability-checks"
```

See `tests/target-capabilities/README.md` for the early compiler-only checks and
the separate missing-provider link control after runtime installation.

## Indirect callbacks

The 16-register ABI uses the call-saved r15 as the static chain. A nested-function
trampoline changes it before entering the nested body. Newly compiled indirect
callers now model that hidden write explicitly, allowing the allocator and normal
frame/CFI machinery to preserve their live values and incoming r15. Direct calls,
other register conventions and the existing indirect sibling-call prohibition
remain unchanged.

This mitigation protects newly compiled callers. An already compiled legacy SDK
or library caller receiving a nested-function trampoline still has the inherited
hazard. Ordinary mixed old/new calls remain a separate ABI check.
`tests/callbacks/README.md` documents the finite defined reproduction, argument,
unwind, mixed-call and frame controls, plus native/slim-LTO runtime-service tests.

## Firmware integration

`integration/sdk-inline.patch` is the consumer build-system change for the
sensor source at `54b6606a11bfa8af50d4fcb3f1630f866550540e`. Its SDK headers
use GNU89 extern-inline with old GCC and C99 inline with newer GCC. The patch
selects the matching semantics and C99 for modern compiler builds, retaining
the legacy compiler's behavior. Modern builds also select CMake's matching
compiler archive wrappers so slim LTO archives have a usable symbol index.
Apply it to an isolated source export or
review it for the maintained consumer repository.

```sh
python3 tools/snapshot-firmware.py "$FIRMWARE_REPOSITORY" \
    54b6606a11bfa8af50d4fcb3f1630f866550540e "$BUILD_ROOT/firmware"
patch -d "$BUILD_ROOT/firmware" -p1 < integration/sdk-inline.patch
python3 tools/check-abi.py --old "$VENDOR_TOOLCHAIN" --new "$BUILD_ROOT/install" \
    --output "$BUILD_ROOT/sdk-abi" --sdk "$JN5169_SDK_DIR" \
    --firmware "$BUILD_ROOT/firmware"
```

Set `BA2_TOOLCHAIN_DIR` to the new installation and use the firmware's normal
board presets and explicit version/public-key inputs. Begin with
`-DOSEN_APPLICATION_LTO=OFF -DCMAKE_EXE_LINKER_FLAGS=-fno-use-linker-plugin`.
This selects native code from the SDK's old fat LTO archives. A modern LTO
build must use the firmware's native-SDK archive preparation and clear that
linker-plugin override. Keep all firmware features enabled when comparing
image sizes. Preserve a failed size/reserve result as a measurement.

The BA backend now emits `b.trap 0` for `__builtin_trap`, including compiler
generated invalid-path traps. This is the processor exception documented in
section 9.5.1 of the [JN5169 data sheet](https://www.nxp.com/docs/en/data-sheet/JN5169.pdf).
It avoids pulling the vendor C library's simulator abort and syscall chain.
The consuming firmware must own the trap vector; the sensor already has
`vTrapHandler` in its exception entries.

Layout equality, successful assembly and mixed relocatable links are static
checks. Target execution, interrupt behavior and radio/SDK operation require
separate qualification before deployment. The runtime installation is a
single JN51xx variant. Generic BA2 CPU configurations are not qualified by it.
The recorded build checks and image sizes are in `QUALIFICATION.md`.

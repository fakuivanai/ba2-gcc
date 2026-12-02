# BA2 GCC

GCC 16.2 for the BA2 processor in NXP's JN516x and JN5169 wireless
microcontrollers. The vendor toolchain stops at GCC 4.7.4. This repository
carries its BA backend forward to current GCC and keeps it compatible with the
NXP SDK: the same ABI and data layout, linking against the SDK's existing
libraries.

The repository holds the BA backend adapted from the vendor's GCC 4.7.4, two
patches to the vendor linker, one test adapted from GCC's test suite, and the
scripts that build the toolchain. The scripts download the full GCC and vendor
binutils sources at the versions pinned in [`sources.json`](sources.json) and
check them by hash. The vendor toolchain and the SDK aren't included.

## Status

The firmware of a set of battery powered JN5169 Zigbee sensors is built with
this compiler, in its production configurations with link time optimization,
and has run on deployed devices since late November 2026.

What has been checked, and how, is in [`QUALIFICATION.md`](QUALIFICATION.md).
In short:

- Every build compares data layouts with the vendor compiler and links objects
  from both compilers together. The calling convention was checked separately,
  by reviewing the generated assembly and by running mixed calls on a
  simulator.
- Selected groups of the GCC test suite (C execute, C++ execute and torture,
  stack alignment) ran on a BA2 instruction set simulator, with GCC 16.2 and
  with GCC 15.3, the version this port pinned before. The known failures are
  listed there.
- Firmware built with GCC 16.2 passed bench trials on JN5169 boards.
- Only the JN51xx runtime (`-mcpu=jn51xx`, ABI 3) is built, and only JN51xx
  code has been run. For the other BA2 CPUs, the checks only compile atomics
  for BA21, BA22 and BA25 and link bare LTO objects for BA22.

## What you need

- **The vendor toolchain.** The build reuses its assembler, object tools and
  JN51xx C library, and compares the ABI against its compiler. It isn't
  redistributed here. The checks in this repository used openlumi's
  [`ba-toolchain-20201219`](https://github.com/openlumi/BA2-toolchain/releases/tag/20201219)
  (`ba-toolchain-20201219.tar.bz2`, SHA256
  `b1f416489fdc8da29304c87f9374711f406edf1c107df7aeeee765af19f86d8c`).
- **A host build environment**: GCC, GNU Make, Python 3.11 or later, patch,
  GMP, MPFR, MPC, zlib, flex, bison, texinfo, and GNU binutils whose `ar`,
  `nm` and `ranlib` support plugins. Or Nix, which supplies all of these.

## Building

### With Nix

[`nix/toolchain.nix`](nix/toolchain.nix) is a function of `pkgs` and the
vendor toolchain. It fetches the pinned archives itself, so the build runs
without network access:

```nix
ba2-gcc = import ./nix/toolchain.nix {
  inherit pkgs;
  vendorToolchain = ba-toolchain; # an unpacked ba-toolchain-20201219
};
```

### Without Nix

Pick a build directory outside the repository:

```sh
python3 tools/prepare.py "$BUILD_ROOT/sources"
bash tools/build-toolchain.sh "$BUILD_ROOT/sources/gcc-16.2.0" \
    "$BUILD_ROOT/build" "$BUILD_ROOT/install" "$VENDOR_TOOLCHAIN"
```

`prepare.py --archive` and `prepare-linker.py --archive` take archives you
already downloaded; both still check the hashes. Arguments after the four paths
go to GCC's `configure`, for example `--with-gmp-include=` and
`--with-gmp-lib=`. `BA2_BUILD_JOBS` sets the number of jobs (two by default,
at nice 10), and `CFLAGS` and `CXXFLAGS` apply to the host compiler build.

Start from fresh source and build directories when changing the installation
prefix or `configure` arguments: an existing GCC build keeps its original
configuration, and the script refuses a GCC build that was configured against
a different linker.

Two messages are expected with GCC 16. In a Nix shell, the compiler wrapper's
format hardening turns a warning in GCC's own `libcpp` into an error, so remove
`format` from `NIX_HARDENING_ENABLE` (the Nix recipe already does). And the
freestanding libstdc++ build prints `Cannot compile std module`: the C++ `std`
module needs hosted headers, so it is skipped.

### What the build does

1. Copies the BA backend into the GCC source tree and registers the target
   ([`tools/apply-port.py`](tools/apply-port.py)).
2. Unpacks the vendor binutils 2.22 source, checks it by hash, applies the two
   linker patches in [`patches/`](patches) and builds and installs `ba-elf-ld`.
   The linker goes in first, so GCC's `configure` binds the corrected one.
3. Builds the C and C++ compilers.
4. Attaches the vendor assembler, object tools and JN51xx C library to the
   installation. The vendor include directory mixes C headers with old C++
   ones; only the C headers are attached, so the old C++ headers stay out of
   the search path. The vendor `ar`, `nm` and `ranlib` don't support plugins,
   so small wrappers hand plugin requests to the host's GNU tools.
5. Builds libgcc for JN51xx and a freestanding libstdc++ and libsupc++.
6. Checks the result: data layout and mixed calls against the vendor compiler,
   C++20 and C++23 library programs, and an archive that mixes native and slim
   LTO objects.

## Using it with the JN5169 SDK

Compile with the flags the SDK uses:

```
-march=ba2 -mcpu=jn51xx -mredzone-size=4 -fshort-enums
```

ABI 3 is the default. Use the JN51xx libgcc that the build installs: the
generic BA2 runtime uses a different register convention.

**Inline functions in SDK headers.** The SDK headers use GNU89 `extern inline`
with old GCC and C99 `inline` with newer GCC. Compile C as C99 or later, and
drop `-fgnu89-inline` if your build passes it for the old compiler. In CMake,
for example, pass `-fgnu89-inline` only when `CMAKE_C_COMPILER_VERSION` is
below 5, and set `CMAKE_C_STANDARD` to 99 otherwise.

**The SDK's libraries contain GCC 4.7 LTO data.** GCC 16 can't read it, but the
libraries also carry native code, which links normally. Either link with
`-fno-use-linker-plugin`, or, to use LTO for your own code, link against copies
of the SDK archives with their `.gnu.lto_*` sections removed. The vendor
`objcopy` needs each section named in full; it doesn't accept wildcards.
Archives of your own that use slim LTO need the GCC 16 `ar` and `ranlib`
wrappers (`ba-elf-gcc-ar`, `ba-elf-gcc-ranlib`) so they get a symbol index; in
CMake, set `CMAKE_AR` and `CMAKE_RANLIB` to `CMAKE_C_COMPILER_AR` and
`CMAKE_C_COMPILER_RANLIB`.

**`__builtin_trap`** emits `b.trap 0`, the processor's trap instruction
(section 9.5.1 of the [JN5169 data sheet](https://www.nxp.com/docs/en/data-sheet/JN5169.pdf)).
GCC also emits it on code paths it isolates as undefined behavior, such as a
null pointer dereference. Without a trap instruction, GCC calls `abort`, which
pulls in the C library's simulator exit code. Your firmware must install a trap
exception handler.

**Atomics.** On a JN5169, the optional compare and swap and atomic add
instructions both faulted; the atomic add raised an illegal instruction
exception. `-mcpu=jn51xx` therefore defaults to `-mno-hard-atomics`. Atomic loads
and stores of aligned words still compile to ordinary instructions, but
compare and swap, exchange and fetch and add on words call library helpers that
nothing provides, so they fail to link. Other BA2 CPUs keep the instructions
enabled, and `-mhard-atomics` turns them back on.

## Changes from the vendor toolchain

The compiler:

- **Ported to GCC 16.2.** The first port was to GCC 15.3. Moving on to 16.2
  needed only fixes for the warnings GCC 16 reports in the backend.
- **Trap instruction.** `__builtin_trap` emits `b.trap 0`, as above.
- **Hardware atomics are optional**, and off for JN51xx, as above.
- **Callbacks through nested functions.** With the 16 register ABI, r15 is
  both a callee saved register and the static chain. A nested function
  trampoline writes r15 before jumping to the nested function, so a caller
  that kept a value in r15 across an indirect call lost it. Indirect calls now
  treat r15 as written by the call. This protects code built with this
  compiler; a library built with the vendor compiler that calls a trampoline
  can still lose its r15 value.
- **LTO version.** The new atomics option changes the target options stored in
  LTO objects, so the BA target uses its own LTO minor version. Linking LTO
  objects from another compiler version fails with a version error instead of
  misreading them. Other targets keep upstream's version.

The linker, built from the vendor binutils 2.22 source with two patches:

- **Merged string sections**
  ([`binutils-merge-relax.patch`](patches/binutils-merge-relax.patch)).
  During relaxation the linker added the output section's address twice for
  local symbols in merged string sections. A large negative addend could then
  look small enough for a short instruction, and the final link failed with an
  `R_BA_16` relocation overflow. The patch computes the offset inside the
  merged section first and adds the section address once.
- **Exception frame tables**
  ([`binutils-eh-frame-relax.patch`](patches/binutils-eh-frame-relax.patch)).
  When relaxation shrank the call frame instructions in `.eh_frame`, the linker
  still wrote each frame's address range at its old offset. The write could
  land on the next frame's augmentation length, and exceptions then crashed
  in the unwinder. The patch writes each range at its final position.

## Tests

The build runs the static checks itself. The scripts below go further and
take every input explicitly. Each writes its results to an output directory:
`check-abi.py` can reuse one, `check-merge-relax.py` accepts an existing empty
one, and the others require a new one.

| Script | What it checks | Needs |
| --- | --- | --- |
| [`check-abi.py`](tools/check-abi.py) | Layouts against the vendor compiler, and links of mixed objects; with `--sdk`, also the layouts of SDK types | Vendor toolchain; optionally the JN5169 SDK |
| [`check-merge-relax.py`](tools/check-merge-relax.py) | The merged string section fix, comparing the patched linker (`--linker`) with the original (`--baseline-linker`) | Vendor toolchain, both linkers, simulator, worker command |
| [`check-eh-frame-relax.py`](tools/check-eh-frame-relax.py) | The exception frame fix, against the original linker | Vendor assembler, original and patched linkers, worker command |
| [`check-target-capabilities.py`](tools/check-target-capabilities.py) | Atomics defaults and options, and LTO version checks | Vendor tools, a GCC 15 build from before the atomics option |
| [`check-callbacks.py`](tools/check-callbacks.py) | r15 across trampolines, mixed old and new calls, unwinding | Vendor compiler, an earlier modern compiler, simulator, linker script |
| [`check-runtime-services.py`](tools/check-runtime-services.py) | C++ runtime paths that the atomics policy changed | Simulator, linker script, the exit wrapper `check-callbacks.py` builds |

The simulator is any BA2 instruction set simulator that takes `--max-steps N`
and `--result FILE` (and `--profile NAME` for the callback and runtime checks)
and writes the result as JSON: `status` (`exit` when the program ended
normally), `exit_code`, and `registers`, which the merged string check reads r8
from. The callback and runtime checks use the `compiler` profile, and their
linker script must match that profile's memory map. The simulator used for the
results in `QUALIFICATION.md` is [BA2 simulator](https://github.com/fakuivanai/ba2-sim),
a BA2 port of or1ksim. Its `tools/dejagnu` runs the GCC test suite groups, and
its README says how.

`--worker-prefix` is the path of a JSON file holding a command, as a list of
arguments ending in `--`, that wraps the compile, link and simulator steps,
such as a job queue client; version queries and some inspections run directly.
The scripts insert `--label LABEL --` before the step's own command, so the
command must accept that. The two linker checks require it; the callback,
runtime services and capability checks take it optionally; `check-abi.py`
doesn't use one.

[`tests/callbacks/README.md`](tests/callbacks/README.md) and
[`tests/target-capabilities/README.md`](tests/target-capabilities/README.md)
describe those two groups in more detail.

## License

The combined work is GPL 3.0 or later ([`COPYING3`](COPYING3)). Each file's
own notice is authoritative. GCC's runtime library exception
([`COPYING.RUNTIME`](COPYING.RUNTIME)) covers only the files whose notice
grants it, and five of the BA runtime files came from the vendor without any
notice. If you distribute firmware or binaries built with this toolchain, read
[`PROVENANCE.md`](PROVENANCE.md) first; it also says where the backend came
from and what was changed.

# Atomics and LTO version tests

These programs check two compiler changes, without running anything on a
target:

- **Hardware atomics.** `-mcpu=jn51xx` defaults to `-mno-hard-atomics`; the
  generic BA2 CPUs keep the compare and swap and atomic add instructions.
- **The BA LTO version.** LTO objects from a compiler with a different BA LTO
  minor version must be rejected, not misread. GCC 16.2 uses minor version 2;
  the GCC 15 builds from before the atomics option used 1.

The files were written for this project and are GPL 3.0 or later.

## Before the runtime is installed

Run the compiler checks right after the compiler and its LTO plugin are
installed:

```sh
python3 tools/check-target-capabilities.py \
  --new "$NEW_PREFIX" --previous "$PREVIOUS_GCC15_PREFIX" \
  --tools "$VENDOR_TOOLCHAIN/bin" --output "$OUTPUT"
```

`--previous` must be a GCC 15 build of this port from before the atomics
option, not the vendor GCC 4.7; this run needs it for the cross version LTO
links. `--tools` is the directory with the vendor `ba-elf-objcopy` and
`ba-elf-nm`. The output directory must not exist yet. `--worker-prefix` works
as described in the main README.

The checks:

- the atomics default for the generic CPUs and for JN51xx, and the result of
  `-mhard-atomics` and `-mno-hard-atomics` given in either order;
- the lock free macros and constants match what the code generator does;
- the optional instructions appear in the output only when enabled;
- with them disabled, word compare and swap, exchange and fetch and add become
  calls to the real library helper symbols;
- C and C++ slim LTO objects link with the compiler that built them, and
  linking them with the other compiler version fails with GCC's LTO version
  error.

The checker reads the verbose compiler output and confirms that each step ran
the `cc1`, `cc1plus` and `lto1` it expects.

## After the runtime is installed

Once libgcc and the C++ runtime are built, check that a program using word
atomics fails to link because the helpers are missing, and not because of
some other missing library or startup file:

```sh
python3 tools/check-target-capabilities.py --runtime-rmw-only \
  --new "$NEW_PREFIX" --tools "$VENDOR_TOOLCHAIN/bin" \
  --output "$RUNTIME_OUTPUT"
```

If a library ever provides those helpers, this check has to change.

## What these tests don't show

Whether a particular chip has the instructions. Turning them off for JN51xx
rests on a JN5169 faulting on both; `-mhard-atomics` is there for a part that
has been shown to have them. Aligned word loads and stores still use ordinary
instructions, so not every `__atomic` builtin fails to link.

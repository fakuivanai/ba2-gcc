# Provenance

## The backend

The BA backend in `gcc/config/ba`, `gcc/common/config/ba` and
`libgcc/config/ba` starts from `gcc-4.7.4-ba-r36379.tar.xz` in
[GravisZro/BA2-toolchain at 077e3c7](https://github.com/GravisZro/BA2-toolchain/tree/077e3c7483dd3af8f4f5a27af5700afdc5211348).
[`sources.json`](sources.json) records the archive's SHA256. The backend
credits Damjan Lampret, Matjaz Breskvar and Uros Bizjak of Beyond
Semiconductor. The files keep their original copyright notices and license
terms.

The vendor archive also touches GCC outside the backend:

- Comparing it with GCC 4.7.4 through the archive's own `MD5SUMS` finds one
  changed core file, `gcc/combine.c`, which widens a constant substitution.
  Upstream GCC already has this fix (checked in GCC 15.3's `gcc/combine.cc`),
  so the port doesn't carry it.
- The vendor added fast paths to `libgcc/longlong.h` that use the BA carry and
  high multiply instructions. The JN51xx configuration doesn't have them, so
  the port uses GCC's generic routines.

No other vendor change to GCC is applied.

Besides copying the backend in, [`tools/apply-port.py`](tools/apply-port.py)
registers the target with GCC and sets a BA specific LTO minor version in
`gcc/lto-streamer.h`. Other targets keep upstream's version.

## The linker

The linker is rebuilt from `binutils-2.22-ba-r33675.tar.xz` in the same
repository and commit. The source and its notices stay in that archive, which
the build downloads and checks by hash. Two patches in [`patches/`](patches)
change `bfd/elfxx-ba.c` and `bfd/elfxx-ba.h`, applied in this order:

1. `binutils-merge-relax.patch` fixes local symbol addresses in merged
   sections during relaxation.
2. `binutils-eh-frame-relax.patch` tracks where the exception frame address
   ranges end up when relaxation moves them.

`sources.json` records the archive's hash, both patches' hashes, and the hashes
of the two files at each step. The build refuses any
other combination. The assembler and the other binutils programs are the
vendor's, unchanged.

## Tests

The test programs are written for this project, except
`tests/callbacks/nestfunc-unsigned.c`, which adapts GCC's `nestfunc-3.c`.
[`tests/callbacks/README.md`](tests/callbacks/README.md) links the original and
says what changed.

## What is and isn't here

The repository holds the adapted backend, the adapted GCC test above, and the
two linker patches, which quote the vendor binutils source around each change.
The full GCC and binutils sources are downloaded at build time. The vendor
toolchain, the NXP SDK and its Zigbee libraries, and build products aren't
here; users get the vendor toolchain and the SDK themselves, under their own
licenses.

## Modifications

This repository is a modified version of the vendor backend and of the
vendor linker source. The first version, a port to GCC 15.3, is dated
13 November 2026, and the move to GCC 16.2 is dated 17 November 2026. The Git
history records each change and its date; the README summarizes them.

## License

The backend files that came with a notice carry GPL notices for version 1 or
later, 2 or later and 3 or later, and keep them. The linker patches modify binutils source under
GPL 2 or later. The combined port is distributed under GPL 3.0 or later
([`COPYING3`](COPYING3)). Files written for this project that have no notice of
their own, such as the tools, the tests, the Nix recipe and the documentation,
are also GPL 3.0 or later. Each file's own notice is authoritative.

GCC's runtime library exception ([`COPYING.RUNTIME`](COPYING.RUNTIME)) applies
only to files whose notice grants it. Five BA runtime files have no copyright or
license notice, in the vendor archive or here:

- `libgcc/config/ba/ba.S` (software multiply and divide)
- `libgcc/config/ba/crti.S` and `libgcc/config/ba/crtn.S`
- `libgcc/config/ba/sfp-machine.h`
- `libgcc/config/ba/t-ba`

Whether the exception covers these files, and so code linked with them, is
unresolved. One compiler file, the build fragment `gcc/config/ba/t-ba`, has no
notice either.

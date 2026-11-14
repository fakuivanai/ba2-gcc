# Source provenance

The maintained backend starts with `gcc-4.7.4-ba-r36379.tar.xz` from
[GravisZro/BA2-toolchain at 077e3c7](https://github.com/GravisZro/BA2-toolchain/tree/077e3c7483dd3af8f4f5a27af5700afdc5211348).
`sources.json` records the immutable archive hash. The backend source credits
Damjan Lampret, Matjaz Breskvar and Uros Bizjak, including Beyond Semiconductor
email addresses. The files retain their original copyright notices and license
terms. This source does not support attributing the backend to Silicon Labs.

The original backend files have GPL version 1-or-later, 2-or-later or 3-or-later
notices. The combined port is distributed under GPL-3.0-or-later. Runtime files
retain their GCC runtime library exception where specified. See `COPYING3`
and `COPYING.RUNTIME`; individual file notices remain authoritative.

The port targets the GNU GCC source release pinned in `sources.json`.
It does not contain the full GCC source, vendor SDK, Zigbee archives, assembler,
linker, downloaded archives or compiler build products. Users supply the vendor
SDK and tools separately under their applicable licenses.

The linker correction uses the same repository's pinned
`binutils-2.22-ba-r33675.tar.xz`. `sources.json` records its archive hash and the
original, merge-only and final `bfd/elfxx-ba.c` hashes, original/final
`bfd/elfxx-ba.h` hashes and both patch hashes. The first maintained patch corrects
local merged-symbol address normalization during relaxation. The second tracks
synthetic exception-frame range-field locations across fragment relaxation.
The first patch remains unchanged and is applied before the second. The full source
and its copyright/license notices stay in the verified external archive.
The linker is rebuilt from that source; the assembler and remaining vendor
utilities are unchanged.

Comparison against the vendor archive's original GCC 4.7.4 `MD5SUMS` found one
changed GCC core implementation file, `gcc/combine.c`. Its widened constant
substitution fix is already in GCC 15.3's `gcc/combine.cc`. The vendor additions
to `libgcc/longlong.h` provide BA instruction fast paths. GCC's generic routines
remain the initial JN5169 implementation, which lacks carry and high-multiply
instructions. The port does not apply unrelated vendor core patches.

The maintained GCC integration also selects a BA-only LTO minor version in
`gcc/lto-streamer.h` through `tools/apply-port.py`, after importing the target
configuration. The non-BA default remains upstream's value. The callback and
capability fixtures are original regression controls, except the explicitly
provenance-marked unsigned derivative of GCC's `nestfunc-3.c`. The EH fixture is
an original small reproducer for the pinned backend's FDE relaxation contract;
its checker reads ELF32 layouts from the corresponding standard record format.

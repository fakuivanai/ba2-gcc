# Qualification

What has been checked, how, and what is still open. The port was first made
against GCC 15.3 and then moved to GCC 16.2; each version has its own section.

Unless a section says otherwise, programs ran on a BA2 instruction set
simulator (a BA2 port of or1ksim, not published yet), not on hardware.

## GCC 16.2

### Every build

The build checks data layout and mixed calls against the vendor compiler,
compiles the C++20 and C++23 library programs, and links an archive that mixes
native and slim LTO objects (see the README's build steps). The Nix recipe and
the plain scripts produce the same `.text` for `tests/codegen.c`.

### GCC test suite

Four groups of the GCC test suite ran with up to 750 million simulated
instructions and 180 seconds per compile or run, in 18,218 simulator runs:

| Group | PASS | FAIL | UNRESOLVED | UNSUPPORTED | XFAIL |
| --- | ---: | ---: | ---: | ---: | ---: |
| C execute | 26,603 | 8 | 1 | 125 | 0 |
| C++ execute | 9,344 | 26 | 13 | 772 | 13 |
| C++ torture | 9,889 | 22 | 15 | 626 | 105 |
| C++ stack alignment | 148 | 0 | 0 | 72 | 0 |

These count result lines, not programs. Compared with GCC 15.3, no test fails
at run time that didn't before. The failures:

- **`va-arg-24.c`**, new with GCC 16, fails to link in one of its eight builds
  (`-O2 -flto -fuse-linker-plugin -fno-fat-lto-objects`): an `R_BA_16_PCREL`
  relocation to a symbol in the vendor simulator startup object
  (`crt0.o`) doesn't fit. The other seven builds pass. It looks like a branch
  range problem in that link rather than code generation, but it is still
  open.
- **`pr61636-2.C`** is the only C++ test that fails at run time, with both
  GCC 15.3 and 16.2. It expects an empty closure to have the host's size, but
  BA2 rounds every structure up to at least four bytes. With that minimum
  lowered, it passes. This is a test assumption, not a code generation bug.
- The C++ failures new with GCC 16 all fail to compile: they need hosted
  library headers the freestanding libstdc++ lacks (`<vector>`,
  `std::make_unique`), C++26 reflection (`<meta>`), or a particular warning.
- The remaining failures fail with GCC 15.3 too.

The other groups of the GCC test suite haven't run.

### Focused checks

With the toolchain at the current commit, the ten callback programs, both
variants of the C++ runtime services program, and the missing atomics helper
check pass (see [`tests/`](tests)). The original merged string section
reproducer, `20030928-1.c`, passes in all eight ways of building it.

The data layouts of the SDK's public types match the vendor compiler across 521
SDK headers compared as C and 520 as C++.

### Hardware

A JN5169 Zigbee sensor firmware, for battery powered contact and motion
sensors, is built with this compiler, with application LTO and every feature
enabled. On bench boards it booted, slept and woke with retained memory, passed
its cryptographic known answer tests and applied authenticated delta updates.
It has run on deployed devices since late November 2026. That firmware is one
program: it exercises the code paths it uses, not the whole compiler.

## GCC 15.3

### Static checks

- Data layouts match the vendor GCC 4.7.4 byte for byte, for generic probes
  and for the SDK's own structures: short enums, packed fields, bitfields, and
  `double` and `long double` under `-msingle-float`.
- All twelve combinations of vendor and new objects, as caller and callee, link
  at `-O0`, `-Os` and `-O2`. Their assembly agrees on arguments in r3 to r8,
  results in r3 and r4, arguments split between registers and stack, variadic
  save areas, structure returns and `stackstruct`.
- Arithmetic, software floating point conversions, packed and volatile access
  and dynamic stack frames assemble with the vendor assembler and use no
  register or instruction the JN51xx configuration lacks.

### Firmware builds

The sensor firmware above built for both boards, with and without application
LTO, with every feature enabled, and passed all of its own link checks: startup
code, stack and RAM budgets, the protected boot prefix, and a 2,048 byte flash
reserve. Application LTO saved about 6 KB per image.

### The merged string section linker bug

A GCC test, `gcc.c-torture/execute/20030928-1.c`, failed to link with both the
vendor compiler and the new one. The cause was the vendor linker's relaxation
of merged string sections (see the README). With the patched linker, the same
objects link and run correctly.

`check-merge-relax.py` has 20 cases: the original linker fails five, the
patched one fails none. The cases cover section, local and global symbols,
strings merged across two objects, reversed input order, nonzero offsets and
other image bases. The expected values come from the final symbol addresses
computed on the host.

After the fix, the firmware images rebuilt byte for byte identical to the ones
from before it.

### GCC test suite

The same four groups of the GCC test suite ran with GCC 15.3, and with the
vendor GCC 4.7.4 for comparison, in 29,492 simulator runs in all. GCC 15.3's
results:

| Group | PASS | FAIL | UNRESOLVED |
| --- | ---: | ---: | ---: |
| C execute | 26,410 | 20 | 12 |
| C++ execute | 7,501 | 17 | 25 |
| C++ torture | 9,792 | 22 | 50 |
| C++ stack alignment | 148 | 0 | 0 |

GCC 15's test suite is smaller than GCC 16's, so the counts don't compare
directly.

### Callbacks through nested functions

A small program that keeps values live across a call through a trampoline
returned the wrong result with both the vendor compiler and the new one, in
the simulator and on a JN5169. With the fix, the ten programs built from
[`tests/callbacks`](tests/callbacks) pass. A review of the RTL, disassembly and
CFI confirmed the r15 save and restore and the unwind information at each
call. Indirect callers that didn't use r15 before grow by 14 bytes each; direct
calls and ABI 1 are unchanged.

### Atomics and LTO versions

The atomics and LTO version checks pass: ten atomics cases, eight slim LTO
links with matching versions, eight rejected links across versions, and two
native links. With the JN51xx default, the compiler emits no compare and swap
or atomic add, and a program that needs word atomics fails to link on the
missing helpers. None of the fourteen runtime archives and startup objects
contains either instruction, LTO data, or a reference to an atomic helper.

### Random programs

Eight fixed Csmith programs were built 96 ways: by two compilers, at `-O0`,
`-Os` and `-O2`, as native code and with slim LTO. Every build printed the same
checksum as the program built for the host.

### The exception frame linker bug

The first slim LTO build of `runtime-services.C` crashed in the unwinder. The
vendor linker had overwritten part of `.eh_frame` (see the README). Relinking
the same object with the patched linker fixed it, and both variants now pass.

## What is still open

- Interrupts, the radio and SDK calls, retained memory across sleep, and
  firmware updates are covered only by one firmware's bench trials and field
  use, not by tests aimed at the compiler.
- Atomics: the JN51xx default rests on one JN5169. Another part might have the
  instructions.
- A library built with the vendor compiler that calls a nested function
  trampoline still loses its r15 value.
- Unwinding asynchronously from inside an epilogue is untested.
- The `va-arg-24.c` slim LTO link failure with GCC 16.2.
- Only the JN51xx configuration is built. The generic BA2 CPUs aren't tested.
- The simulator isn't published, so the simulator results can't be reproduced
  from public sources yet.

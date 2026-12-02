# Qualification

What has been checked, how, and what is still open. The port was first made
against GCC 15.3 and then moved to GCC 16.2; each version has its own section.

Unless a section says otherwise, programs ran on a BA2 instruction set
simulator, [BA2 simulator](https://github.com/fakuivanai/ba2-sim), not on
hardware.

Commit hashes refer to this repository's published history. Before publication,
an internal notes file was removed from every commit; the builds named here
were made from the same sources plus that file.

## GCC 16.2

### Every build

The build checks data layout and mixed calls against the vendor compiler,
compiles the C++20 and C++23 library programs, and links an archive that mixes
native and slim LTO objects (see the README's build steps). The Nix recipe and
the plain scripts produce the same `.text` for `tests/codegen.c`.

### GCC test suite

Four groups of the GCC test suite ran on the plain build of commit `61a727c`,
with up to 750 million simulated instructions and 180 seconds per compile or
run, in 18,218 simulator runs, using the simulator's test runner at
[commit 9b5ea19](https://github.com/fakuivanai/ba2-sim/tree/9b5ea1954d0b1d7a688dbbe02f99be9cbc72ddbb/tools/dejagnu).
The later commits up to this one leave the backend and linker sources
unchanged. They add the Nix recipe and documentation, and make the installed
`ar`, `nm` and `ranlib` wrappers name an absolute `bash` instead of
`/usr/bin/env bash`.

| Group | PASS | FAIL | UNRESOLVED | UNSUPPORTED | XFAIL |
| --- | ---: | ---: | ---: | ---: | ---: |
| C execute | 26,603 | 8 | 1 | 125 | 0 |
| C++ execute | 9,344 | 26 | 13 | 772 | 13 |
| C++ torture | 9,889 | 22 | 15 | 626 | 105 |
| C++ stack alignment | 148 | 0 | 0 | 72 | 0 |

These count result lines, not programs. The two tests that fail at run time
also failed at run time with GCC 15.3. The failures:

- **`va-arg-24.c`**, new with GCC 16, fails to link in one of its eight builds
  (`-O2 -flto -fuse-linker-plugin -fno-fat-lto-objects`): an `R_BA_16_PCREL`
  relocation to a symbol in the vendor simulator startup object (`crt0.o`)
  doesn't fit. That build counts once as FAIL and once as UNRESOLVED, for the
  run it couldn't do. The other seven builds pass. It looks like a branch range
  problem in that link rather than code generation, but the cause is still
  open.
- **`fprintf-2.c`** fails in seven runs, as it does with GCC 15.3. These are
  the remaining C failures.
- **`pr61636-2.C`** fails in three runs, as it does with GCC 15.3. It expects
  an empty closure to take one byte, but the default BA2 layout gives it four.
  With `-mstructure-size-boundary=8` it passes. This is a test assumption, not
  a code generation bug.
- **`vla15.C`** ran past the simulator's step limit, so it counts as
  UNRESOLVED.
- Four C++ FAIL lines are scans of the compiler's IPA dumps (`pr60640-4.C`
  three times, `pr67056.C` once). The same builds compiled and ran correctly;
  only the expected text in the dump didn't match.
- The other C++ failures are compile or diagnostic checks. They include tests
  that need parts of the hosted library the freestanding libstdc++ lacks
  (`<vector>`, `std::make_unique`), C++26 reflection (`<meta>`, ten failures),
  a particular warning, and a variadic thunk the backend doesn't support
  (`pr81812.C`).

The other groups of the GCC test suite haven't run.

### Focused checks

With the Nix build of commit `126a2bc`, the ten callback programs, both
variants of the C++ runtime services program, and the missing atomics helper
check pass (see [`tests/`](tests)). The original merged string section
reproducer, `20030928-1.c`, passes in all eight ways of building it.

On the plain build, 521 C types and 520 types shared by C and C++, from 81 SDK
headers, have the same layout as with the vendor compiler. This comparison is
separate from the smaller `tests/abi/sdk-layout.c` probe.

### Hardware

A JN5169 Zigbee sensor firmware, for battery powered contact and motion
sensors, is built with this compiler, in its production configurations with
application LTO. That firmware is one program: it exercises the code paths it
uses, not the whole compiler.

- **Bench.** Built with GCC 16.2 from this port, signed images booted on bench
  boards, slept and woke with retained memory, and applied authenticated delta
  updates. A separate run on the chip passed the cryptographic known answer
  tests.
- **Field.** The release built with the Nix build of `126a2bc` has run on
  deployed devices since late November 2026.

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
- Only the JN51xx runtime is built, and only JN51xx code has been run. For the
  other BA2 CPUs, the checks only compile atomics for BA21, BA22 and BA25 and
  link bare LTO objects for BA22.

# GCC 15.3 build qualification

The C/C++ compilers, JN51xx libgcc and matching freestanding libstdc++/libsupc++
built from the pinned GCC source. The installed prefix passes the original ABI
and code-generation probes in this repository. The original build results below
predate the later simulator campaigns. No silicon execution has been performed.

## Static checks

- Generic and actual SDK data layouts match the pinned GCC 4.7.4 compiler
  byte for byte. Checks include short enums, packed fields, bitfields and the
  distinct double/long-double behavior under `-msingle-float`.
- All twelve caller/callee object combinations link at O0, Os and O2.
  Assembly review agrees on r3-r8 arguments, r3/r4 results, split stack words,
  varargs save areas, structure returns and `stackstruct` handling.
- Arithmetic, software-float conversion, packed/volatile access and dynamic
  stack-frame probes assemble with the vendor tools. Their generated code
  uses no high general registers or checked JN51xx-disabled instructions.
- `__builtin_trap` emits the assembler-verified two-byte `b.trap 0` instruction
  without an abort reference. An archive containing both native and slim LTO
  objects links using the matching GCC plugin through the installed wrappers.
- C++20 language and C++23 expected/optional/span probes compile with the
  matching freestanding headers.

## Complete firmware builds

Inputs are sensor source `54b6606a11bfa8af50d4fcb3f1630f866550540e` with the
reviewable `integration/sdk-inline.patch`, its exact submodule pins, prepared
JN-SW4170 b1840, vendor toolchain 20201219, and the pinned prepared ETL 20.49.0.
The sensor revision's `sdk/dependencies.json` and Nix recipes determine those
external inputs. Qualification uses version `0x00020140`, build date `20261113`
and RFC 8032 test public key
`d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a`.
These are build fixtures, not release inputs for deployed sensors.

Management, helpers, diagnostics, delta OTA and recovery stay enabled. Both
build modes pass the normal 2,048-byte reserve and all existing runtime/startup,
scheduler ownership, RAM/stack and protected-prefix linkage checks.

| Board | Application LTO | Body bytes | Free bytes |
| --- | --- | ---: | ---: |
| Contact | Off | 252,912 | 7,536 |
| PIR | Off | 256,160 | 4,288 |
| Contact | On | 246,864 | 13,584 |
| PIR | On | 249,664 | 10,784 |

The native mode disables the linker plugin for legacy fat SDK archives. The
LTO mode uses the consumer's prepared native SDK archives and optimizes only
its selected application objects. No field limits or features were removed.

## Linker execution regression

Compiler-test simulation exposed the inherited vendor linker's merge-section
relaxation defect using GCC execute test `20030928-1.c`. Both the original
compiler and the GCC 15 port produced affected objects. The corrected linker
links those unchanged objects, and both resulting programs exit successfully
in the BA2 test model. The compiler backend is unchanged by this correction.

All 20 bounded linker cases pass with the correction. The original linker
fails five merged-local negative-addend cases. Controls cover section and
global symbols, duplicate/suffix merging across two objects, reversed input
order, nonzero offsets, alternate image bases and 32-bit arithmetic. Object
inputs are shared between linkers; expected values use final symbol addresses
and host integer arithmetic. The small model is an additional execution check,
not an independent silicon oracle.

The patched linker builds from its verified archive with host GCC 15. Its
installation, overlay and vendor-attachment checks pass, including removal of
the temporary overlay without breaking installed tools. Freshly configured and
rebuilt GCC drivers and collect2 select that installed linker by default.
The unchanged target frontends and runtimes pass five ordinary-driver controls,
including the original failing object and native/LTO C and C++20 programs.
No linker-selection override is needed.

Both frozen firmware boards then rebuilt in native and application-LTO modes
with those drivers and the repaired linker. Every post-link guard and the
2,048-byte reserve passed. All four ELF files and raw binaries are byte-identical
to their original GCC 15 fixtures, with the same sizes in the table above.
The source, target frontend and runtime component hashes remained unchanged.
This is comparison with the earlier modern-compiler fixtures, not legacy
protected-prefix byte identity or silicon qualification.

## Remaining execution qualification

Relocatable links and assembly review do not execute calling conventions or
instruction semantics. Target tests must cover both mixed-object directions,
arithmetic/runtime helpers, preserved registers and stack alignment. Interrupts,
radio/SDK calls, retained sleep, protected-prefix behavior and update compatibility
still require bench qualification. These results support a development compiler
and complete firmware builds; they do not establish deployment readiness.

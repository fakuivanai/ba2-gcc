# GCC 15.3 build qualification

The C/C++ compilers, JN51xx libgcc and matching freestanding libstdc++/libsupc++
built from the pinned GCC source. The installed prefix passes the original ABI
and code-generation probes in this repository. The original build results below
predate the later simulator campaigns. Those campaigns execute in software.
Separately bounded physical controls are described below; firmware-wide hardware
qualification remains outstanding.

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

## Later compiler and runtime controls

The full compiler-test baseline completed eight C/C++/stack-alignment source
groups with 29,492 actual simulator invocations. Historical component outcomes
are 71,509 PASS, 68 FAIL, 125 UNRESOLVED, 1,890 UNSUPPORTED and 131 XFAIL.
Explicit old-C source-group replacement removes one partial compilation PASS,
producing 71,508 consolidated PASS rows. These are outcome rows, not program
counts, and the retained failures are not relabelled by later controls.

Old C selected 1,337 primary candidates, of which 1,331 produced outcomes and six
were excluded by original versioned `.x` scripts. New C selected 1,809 candidates,
with 1,808 outcome-bearing sources and one original `.x` exclusion. Earlier
250-million-step and later 750-million-step C budgets remain separate, with
180-second leased execution limits. Unsupported tests, expected failures, hosted
filesystem/signal requirements and invalid target source preconditions remain
distinct from compiler or instruction failures.

A finite defined trampoline control exposed the inherited hidden-r15 hazard with
both old and modern compilers in the software model. Separate finite controls
on a JN5169 also returned the wrong result for both compilers, with normal helper
completion and correct inputs. This bounded evidence concerns that callback
shape, not the full software campaign or firmware behavior. The caller mitigation
passes ten focused software programs with C/C++ slim LTO, register/stack/variadic
arguments, wide returns, exception unwinding and genuine ordinary old/new object
calls. Independent RTL/disassembly/CFI review confirms r15 saves/restores and
call-site unwind information. Otherwise-r15-unused indirect callers grow by
14 bytes each, with unchanged maximum CFA offset; direct and ABI1 controls stay
unchanged. Asynchronous epilogue unwinding is outside these controls.

The fresh combined compiler passes ten atomic capability/option-precedence cases,
eight matching-version slim-LTO links, eight exact bidirectional 15.1/15.2
rejections and two native C/C++ links. The JN default advertises no word CAS,
reports integer/pointer lock-free level 1 and false always-lock-free constants,
and emits no optional CAS/add instructions. The runtime missing-provider control
fails specifically for the real word RMW helpers, with ordinary CRT/libraries
present. Fourteen fresh runtime archive/CRT files contain native code, no optional
CAS/add instructions, no LTO sections and no atomic/sync helper symbol references.

A separate final-compiler regression regenerated eight fixed Csmith seeds with
unchanged portable-aligned options. All sources and ILP32 host O0/O2 checksum
oracles match the original baseline. All 96 old/new × O0/Os/O2 × native/slim-LTO
comparisons pass. The 859 installed compiler/runtime components are unchanged
before and after this bounded regression.

The new finite runtime-service fixture covers terminate/new_handler registration,
once-only static initialization, and exception_ptr capture/copy/rethrow/destruction.
Native passes. Its first slim-LTO link exposed the second BFD defect and trapped
in the unwinder; the valid saved assembly and pre-link object remain retained.
Relinking that unchanged saved-LTRANS native object with the EH-corrected linker
exits successfully, as does the unchanged native counterpart. The same exact
source also passes slim LTO under the earlier compiler/configuration.

Final ordinary-driver C and C++ native/slim-LTO programs all exit zero, and both
native/slim-LTO runtime-service variants exit zero on the published software
model in compiler profile. Verbose frontend identities match the preserved
compiler, and the default linker resolves to the owned EH-corrected executable
without linker-selection overrides.

All four final frozen firmware builds pass the existing runtime/startup,
scheduler ownership, RAM/stack, protected-prefix linkage and 2,048-byte reserve
guards. Source base `54b6606a11bfa8af50d4fcb3f1630f866550540e`, its reviewed
integration, SDK, ETL, feature settings, version/date and public test key remain
unchanged. All 1,667 source inventory entries match the earlier fixtures, and
all 862 installed prefix inventory entries remain unchanged after the builds.

| Board | Application LTO | Body bytes | Free bytes |
| --- | --- | ---: | ---: |
| contact | Off | 252,896 | 7,552 |
| pir | Off | 256,144 | 4,304 |
| contact | On | 246,896 | 13,552 |
| pir | On | 249,696 | 10,752 |

Vendor disassembly finds zero optional CAS/AADD instructions in the four final
linked instruction sections. Compared with the earlier modern fixtures, native
images are 16 bytes smaller and LTO images are 32 bytes larger. These builds
include the later compiler/runtime corrections and have separate hashes; the
byte-identity result for the earlier linker-only stage remains historical.
No firmware boot or deployment is claimed by these build checks.

## Remaining execution qualification

Selected mixed-object, arithmetic/runtime, preserved-register, stack-alignment
and callback controls have executed in the software model as recorded above.
The bounded physical helper observations cover only their specific instruction
and callback shapes. Broader ABI/instruction coverage, interrupts, radio/SDK
calls, retained sleep, protected-prefix behavior and update compatibility still
require bench qualification. These results support a development compiler and
complete firmware builds; they do not establish deployment readiness.

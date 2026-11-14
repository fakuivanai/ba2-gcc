These fixtures exercise the 16-register callback convention through defined
unsigned arithmetic and natural register allocation. The small live-value
control expects 155. The seven volatile inputs total 143 and the captured
value plus argument total 12. It has no register-bound assembly.

`nestfunc-unsigned.c` derives from GCC 15.3.0's
[`gcc.c-torture/execute/nestfunc-3.c`](https://gcc.gnu.org/git/?p=gcc.git;a=blob;f=gcc/testsuite/gcc.c-torture/execute/nestfunc-3.c;hb=releases/gcc-15.3.0).
The original file SHA256 is
`36e09b03bf4fb33aff71bf3b149530a02194a8f3955e5d7b210548e1aeb1c8e6`.
Every `long` type becomes `unsigned long`, so accumulation and subtraction
have defined wrap behavior. The expected low 32 bits remain `0xbecfcbf5`.
The original signed-overflow test is not part of these fixtures. The other
fixtures are original regression controls for this project.

Run the checker from the repository with explicit compiler, model and linker
inputs. Its output directory must be fresh and outside the repository and
compiler prefixes. `NEW_PREFIX` is the compiler under test, `BASELINE_PREFIX`
is an earlier modern compiler for frame comparison, and `LEGACY_PREFIX` is
the GCC 4.7 SDK compiler for ordinary mixed calls. The model must implement
the `--profile`, `--max-steps` and `--result` interface used below.

```sh
python3 tools/check-callbacks.py \
  --new "$NEW_PREFIX" \
  --baseline "$BASELINE_PREFIX" \
  --legacy "$LEGACY_PREFIX" \
  --frontend-dir "$NEW_PREFIX/libexec/gcc/ba-elf/15.3.0" \
  --model "$MODEL" \
  --linker-script "$LINKER_SCRIPT" \
  --worker-prefix "$WORKER_PREFIX_JSON" \
  --output "$OUTPUT"
```

The worker prefix is optional for a standalone serial run. During a shared
campaign, pass the common JSON command array ending in `--`. GNU `timeout`
runs inside that worker lease, so queue time does not consume the execution
budget. Target executions default to one million instructions. The default
flags are `-march=ba2 -mcpu=jn51xx -mredzone-size=4 -fshort-enums`.

The checker builds the bundled exit wrapper as a native object. It preserves
main's return code rather than relying on the SDK CRT to keep it through
finalization. It does not qualify process-exit destructor handling. An explicit
`--wrapper` object can retain the wrapper used by an earlier qualification.
The supplied linker script must place the SDK CRT and program in memory
accepted by the model's compiler profile. The compiler drivers retain their
configured assembler, linker and runtime dependencies. The checker records
their verbose logs and hashes the selected runtime archives and CRT objects.
It does not construct a standalone toolchain.

The programs cover both implicated O3 configurations, C and C++ slim LTO,
void and value calls, six register arguments, outgoing stack arguments,
variadic callbacks, wide returns, exception unwinding through a C trampoline,
and ordinary old/new calls in both directions. Every expected pass requires a
zero host execution status and a model result with guest exit zero. Verbose
compiler logs must identify the expected `cc1`, `cc1plus` and `lto1` paths and
unchanged hashes. The legacy version query must identify GCC 4.7.

Frame fixtures also retain expansion and prologue/epilogue RTL, disassembly,
symbol sizes and CFI. The receipt summarizes code size and recorded CFA growth
for each caller, and hashes the evidence. Those observations do not certify
unwind correctness. An independent review must confirm the r15 call clobber,
save/restore and call-site CFI, the direct-call and ABI1 negative controls,
and continued rejection of indirect sibling jumps. The checker explicitly
leaves `qualification_complete` false and records that it has not performed
this independent review. A zero checker status means its functional and tool
binding checks passed. Asynchronous epilogue unwinding remains outside these
controls.

The caller mitigation protects newly compiled indirect callers. It does not
repair an already compiled legacy library that receives a nested-function
trampoline. The ordinary mixed-call controls do not qualify that legacy
callback path. All results are software-model observations unless a separate
hardware receipt establishes a narrower physical result.

`runtime-services.C` separately exercises the single-threaded runtime paths
affected by atomic capability selection: terminate/new-handler registration,
once-only local static initialization, and exception_ptr capture, copying,
assignment, rethrow and destruction. It uses `<new>` and `<exception>` only.
Run its native and slim-LTO controls with the native wrapper object produced
by the callback checker:

```sh
python3 tools/check-runtime-services.py \
  --prefix "$NEW_PREFIX" --model "$MODEL" --wrapper "$WRAPPER" \
  --linker-script "$LINKER_SCRIPT" --worker-prefix "$WORKER_PREFIX_JSON" \
  --output "$RUNTIME_OUTPUT"
```

This checker requires actual frontend identities, a zero host execution
status and guest exit zero. Its one-million-instruction and 90-second limits
apply separately to each program, after acquiring the optional worker lease.

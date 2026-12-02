# Callback tests

With the 16 register ABI, r15 is both a callee saved register and the static
chain. A nested function trampoline loads r15 before it jumps to the nested
function, so a caller that kept a value in r15 across an indirect call used to
lose it. These programs check the fix: indirect calls now treat r15 as written
by the call. Every program uses unsigned arithmetic, so its expected result is
defined, and none of them pins values to registers by hand.

| File | What it checks |
| --- | --- |
| `trampoline-live-value.c` | Seven values live across a call through a trampoline. Expects 155: the inputs add up to 143, the captured value and the argument to 12. |
| `nestfunc-unsigned.c` | GCC's own nested function test, in unsigned arithmetic. |
| `indirect-arguments.c` | Register, stack and variadic arguments, void calls and wide results through indirect calls. |
| `indirect-frames.c` | The prologue, epilogue and CFI of indirect callers, compared with direct callers. |
| `unwind-caller.c`, `unwind-main.C` | A C++ exception thrown through a C trampoline. |
| `lto-cxx.C` | An indirect call in C++ built with slim LTO. |
| `mixed-main.c`, `mixed-callee.c` | Ordinary calls between objects from the vendor compiler and this one, in both directions, including a stack argument. |
| `runtime-services.C` | C++ runtime paths that the atomics policy changed (see below). |
| `exit-wrapper.c` | Returns `main`'s result to the simulator without relying on the SDK's startup code to keep it. |

`nestfunc-unsigned.c` is adapted from GCC 15.3.0's
[`gcc.c-torture/execute/nestfunc-3.c`](https://gcc.gnu.org/git/?p=gcc.git;a=blob;f=gcc/testsuite/gcc.c-torture/execute/nestfunc-3.c;hb=releases/gcc-15.3.0)
(SHA256 `36e09b03bf4fb33aff71bf3b149530a02194a8f3955e5d7b210548e1aeb1c8e6`).
Every `long` became `unsigned long`, so the sums wrap instead of overflowing,
and the expected low 32 bits are still `0xbecfcbf5`. The other files were
written for this project.

## Running them

```sh
python3 tools/check-callbacks.py \
  --new "$NEW_PREFIX" \
  --baseline "$BASELINE_PREFIX" \
  --legacy "$VENDOR_TOOLCHAIN" \
  --frontend-dir "$NEW_PREFIX/libexec/gcc/ba-elf/16.2.0" \
  --model "$SIMULATOR" \
  --linker-script "$LINKER_SCRIPT" \
  --output "$OUTPUT"
```

- `--new` is the compiler under test, and `--frontend-dir` is where its `cc1`,
  `cc1plus` and `lto1` must come from. The checker compares the paths and
  hashes in the verbose compiler output against them.
- `--baseline` is an earlier build of this compiler, for comparing frames.
- `--legacy` is the vendor GCC 4.7 toolchain, for the mixed calls.
- `--model` is a BA2 instruction set simulator that takes `--profile`,
  `--max-steps` and `--result`. Each program may run one million instructions.
- `--linker-script` must place the SDK startup code and the program where the
  simulator's `compiler` profile expects them.
- `--worker-prefix`, optionally, is a JSON file holding a command, ending in
  `--`, that runs each step; the timeout applies inside it, so time spent
  waiting in a queue doesn't count.

The checker compiles the trampoline programs at `-O3` with debug information,
at `-O3` with aggressive loop options, and with C and C++ slim LTO; the unwind
programs use `-O2`. A
program passes when the simulator exits normally and the program returns zero.

For `indirect-frames.c` the checker saves the RTL, disassembly, symbol sizes
and CFI, and reports how much each caller grew. It can't judge whether the CFI
is right, so its report always says the qualification is incomplete. A person
has to confirm the r15 save and restore and the CFI at each call, that direct
calls and ABI 1 are unchanged, and that indirect sibling calls are still never
emitted.

## C++ runtime services

`runtime-services.C` covers the C++ runtime paths that changed when hardware
atomics were turned off for JN51xx: registering terminate and new handlers,
static local initialization, and capturing, copying, rethrowing and destroying
an `exception_ptr`. It includes only `<new>` and `<exception>`. Run it as native
code and with slim LTO, using the exit wrapper object the callback checker
built in its output directory:

```sh
python3 tools/check-runtime-services.py \
  --prefix "$NEW_PREFIX" --model "$SIMULATOR" \
  --wrapper "$OUTPUT/native-wrapper/wrapper.o" \
  --linker-script "$LINKER_SCRIPT" --output "$RUNTIME_OUTPUT"
```

## What these tests don't cover

- A library built with the vendor compiler that calls a trampoline still loses
  its r15 value. The fix only covers callers built with this compiler.
- Unwinding asynchronously from inside an epilogue.
- Destructors that run at process exit.
- Hardware. These are simulator results, except where
  [`QUALIFICATION.md`](../../QUALIFICATION.md) records a run on a JN5169.

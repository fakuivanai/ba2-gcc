These tests check the compiler's optional atomic instruction
policy and BA LTO bytecode compatibility. They run no target or device code.
The fixtures are original regression controls under GPL-3.0-or-later.

Run the frontend controls from the repository after the new compiler/plugin
install, before runtime installation:

```sh
python3 tools/check-target-capabilities.py \
  --new "$candidate_prefix" --previous "$previous_gcc15_prefix" \
  --tools "$vendor_prefix/bin" --output "$output_directory" \
  --worker-prefix "$worker_prefix_json"
```

All paths are explicit. The previous compiler must be the immutable pre-gate
GCC 15, whose BA LTO minor version is 1. The new compiler uses minor version 2.
The optional worker prefix is a JSON command array ending in `--`; the checker
places its timeout inside the worker lease. Every output directory must be new.

The matrix checks generic CPU defaults, the JN development default, explicit
positive/negative options in both orders, macro/constant lock-free claims,
actual optional instruction presence, and real unresolved RMW helper symbols.
It records actual frontend paths and hashes from verbose output and checks
them against the real paths resolved through each prefix's pinned libexec
directory. Deliberate reused-frontend symlinks remain explicit dependencies.
C and C++ generic/JN slim objects must link with the matching compiler, and cross-version links must
fail with the exact bytecode-version diagnostic. Native C/C++ positives do
not require target runtime libraries.

After fresh JN libgcc and C++ runtime installation, use a separate output for
the expected absent-software-provider control:

```sh
python3 tools/check-target-capabilities.py --runtime-rmw-only \
  --new "$candidate_prefix" --tools "$vendor_prefix/bin" \
  --output "$runtime_output_directory" --worker-prefix "$worker_prefix_json"
```

This expects the supplied profile's missing word RMW helper link diagnostic,
rather than a missing CRT or ordinary library. Aligned word loads/stores may
still use ordinary instructions; the gate does not promise a blanket rejection
of every `__atomic` builtin. A future valid software RMW provider would require
updating that explicit expected-failure control.

All receipts keep failed attempts, compiler commands, evidence hashes and
actual frontend identities. Macro and software code-generation checks do not
establish physical CAS or AADD availability on a product. JN default-off is a
conservative qualification policy; explicit opt-in is for separately qualified
use. Rebuild old GCC 15 LTO inputs rather than mixing bytecode layouts.

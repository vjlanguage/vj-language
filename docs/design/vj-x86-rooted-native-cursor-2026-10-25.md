# Rooted x86 native execution at the checked cursor

## Cost and cause

The sealed-publication service producer `115a13fec2d14055e32576a4523dd2fca58a38154a3ac9d04ffee57b324bf676`
executes 195,059 checked and 700 native instructions in source Blog API.
There are 18,710 native handoffs, including 18,702 operation handoffs.
Whole-function scalar/mixed admission rejects native execution before any
operation if an unrelated instruction or terminator is unsupported. This
duplicates checked CFG admission and discards useful supported prefixes and
suffixes. Trace instructions overlap native instructions and are not added to
the denominator again.

## Design comparison and disposition

[V8 Sparkplug](https://v8.dev/blog/sparkplug) shares interpreter-compatible
frames and maps native execution to the interpreter position.
[LLVM statepoints](https://llvm.org/docs/Statepoints.html) require live managed
values to remain recoverable across collection boundaries. VJ already owns an
authenticated component frame, initialized flags, operation plans and cursor.
Use those existing boundaries rather than maintaining another whole-function
rooted eligibility/dominance cache. The borrowed-callee proof remains strict.

This is a core execution-owner repair benefiting backend/automation workloads.
Per-operation guards make failures attributable to the actual cursor and make
agent verification reproducible. There is no new public API, selector, value
model, scheduler, GC contract or compatibility owner.

## Invariants before implementation

* The immutable checked function plan owns layouts, block identities, operation
  plans and PHI transfers. Native code uses only that exact frame generation.
* Dispatch authenticates both block identity and instruction range. Adjacent
  block boundaries and permuted block IDs cannot select another block's terminator.
* An unsupported instruction/terminator leaves its cursor and quantum intact.
  Completed instructions are committed once. Missing helpers and uninitialized
  operands cannot consume an unexecuted instruction's quantum.
* Raw loads/stores are restricted to initialized one-word scalar layouts and
  nonshared locals. Managed references remain in checked storage. Calls,
  globals and PHI transfers use the existing checked callbacks and roots.
* Every native branch consumes the common scheduler quantum. Backedge feedback
  uses checked block order rather than numeric block IDs. Yield, cancellation,
  invalidation and deoptimization retain the shared frame/cursor boundary.
* Published executable memory stays immutable. Runtime and serialized/AOT
  emission use the same per-operation code. Owner/version lifetime, concurrency
  and publication are unchanged.
* Trace selection retains its existing proof and suffix accounting. This change
  does not authorize managed operations inside trace regions.

## Migration and acceptance

First reproduce the zero-prefix failure with a direct checked-plan regression.
Then remove the rooted whole-function gates and fix cursor/quantum seams before
enabling mixed execution. Test runtime and serialized images, adjacent/permuted
blocks, budget exhaustion, missing helpers, uninitialized operands and unsupported
terminators. Run the native-owner tests and current source/program/AOT service
gates with GC stress. Compare unchanged workload identities and raw checked/native
counts with the sealed-publication cohort. Emulated x86 measurements establish
correctness and instruction attribution only; native speed and Node ratios stay
unknown. A failed service gate prohibits performance claims and requires an
owning-boundary repair, never restoring a parallel legacy path.

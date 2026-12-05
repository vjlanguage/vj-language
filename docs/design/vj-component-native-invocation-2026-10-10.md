# Canonical Component Native Invocation

Status: canonical ARM64 baseline lowering and ordinary product integration are
implemented candidates. Machine and broader CMake sanitizer checks pass. The paired product CPU
improvement is 4.56% against its predecessor; the CPU gate still fails at 13.39× Node.

The current ordinary activation has one lexical physical frame borrow. Its largest
investigated execution region still decodes checked instructions and repeatedly
resolves component ranges. Use this same storage as the baseline compiler ABI.
The historical continuation ABI has distinct one-word value/local spans and is
not a valid representation of current multiword component values.

## Storage and state

A standard-layout, trivially copyable native storage record borrows canonical word,
initialization, phi staging and destination-bitmap pointers plus their counts.
It includes a lexical helper context and noexcept helper function pointers. It
owns nothing, must not escape its frame execution borrow and cannot be obtained
through a public foreign admission path. Exact frame registration, thread and
root-domain guards precede construction. Compiled entry authority additionally
pins the exact program/function/layout and executable generation.

One POD cursor owns block, next instruction, predecessor and entered state. Both
interpreted and generated execution use that cursor; no translation mirror is
maintained. Native exits will additionally report explicit stop reason, result
value and consumed budget. The native compiler resolves static component offsets
from admitted layouts. Dynamic initialization, shared-cell, callable authority,
array bounds and foreign publication checks remain at their owning boundaries.
Parallel phi transfers use the existing simultaneous staging algorithm.

## Failure and exception contract

The private `execute_native` envelope constructs the POD view and captures helper
exceptions only for generated invocations. Ordinary interpreted `execute` retains
direct C++ operations. Both enter the same guarded canonical storage lease; no
second storage representation is maintained.

Reference publication and phi helpers return Success, Rejected or Exception;
no C++ exception crosses the generated frame. A lexical exception record retains
an exception caught by a helper. On a rejected value no destination is published.
On an exception, the activation keeps its resumable state as the interpreted
contract did. The C++ outer frame owner releases the physical borrow before
rethrowing. Existing direct C++ callback exceptions also release the borrow through
RAII. Helpers must not collect, schedule, suspend, invoke source callbacks or
retain storage/context pointers. Root enumeration and public frame reentry remain
rejected while the borrow is active.

## Executable owner and implementation order

The existing DirectCodeMemory component provides private assembly buffers, protected
copy/cache synchronization, function ranges, unwind registration and allocation
lifetime for qualified macOS ARM64/x86-64. Its memory mechanisms can be reused after
an explicit owner comparison; its historical continuation value ABI cannot.
A new component emitter must compile the fully admitted component CFG directly,
use this storage/cursor contract, keep exact instruction-budget and root mappings,
and publish no partial entry catalog. Do not use a workload recognizer, prepared
entry or conversion to the old Function representation.

First validate shared cursor behavior, multiword/zero-width data, phi, callable
rejection, helper exception retirement and native-storage lifetime through normal
and sanitizer checks. Then implement machine emission and executable pinning,
exercise representative semantic gates, select it through the ordinary product
owner, and run uninstrumented equivalent source/artifact/Node comparisons. A passing
ABI test is not native execution or product parity.

This is core execution infrastructure for backend/automation applications. One
canonical representation simplifies agent inspection and fault recovery. Complexity
is a private POD borrow, stable cursor and explicit no-unwind helper outcomes;
there is no second managed frame or compatibility adapter.

## Historical ABI checkpoint and rejected interventions

Nine normal and nine full native ASan/UBSan targets passed. Fifteen ordinary
source/build/artifact checks and startup rejection of an invalid uncalled body
passed. The native-view fixture verifies exact storage aliasing, public reentry
rejection, wrong-token rejection, failed reference publication, and original OOM
exception propagation after the frame lease retires. This fixture does not execute
generated code. Complete historical input closure is not asserted by these records.

Two earlier designs applied native helper envelopes to the interpreter hot path.
They passed correctness but measured source CPU medians of 0.405121 and 0.411508
ms/valid response. Moving an empty exception record conditionally did not recover
performance. The final design moves no-unwind adaptation to its owning generated
invocation boundary. Its source CPU median is 0.399076 ms (0.394120–0.399640),
2.44% above the earlier literal-owner baseline of 0.389556 ms. The latest artifact
median is 0.399503 ms, and paired Node is 0.028409 ms. Source CPU remains 14.05×
Node. This is a boundary correction, not an accepted overall performance gain.

The [paired comparison](../plan/evidence/component-native-invocation-lease-performance-stage-1791587309357856000/derived-comparison.json) (unavailable)
retains all three 15-second rounds per source/artifact/Node lane, concurrency 16,
unchanged application/data/response contract and independent replay. Node server
capacity, filesystem coldness and separate listen readiness remain unqualified.
At that historical checkpoint, native exit/budget records, executable ownership,
machine emission and ordinary product selection were not implemented. The
subsequent candidate below now implements them; performance acceptance is pending.

## Baseline lowering contract

The first qualified port is macOS ARM64. An immutable executable owner pins the
exact checked program and all function layouts. Entries are private; activation
attachment requires identical program identity, and frame invocation still uses
the exact registered-token lease. Unsupported targets reject compilation before
publication. Machine code preserves the canonical frame; no legacy continuation
conversion is used.

The control record reports remaining instruction budget and an explicit exit:
handoff to the common semantic owner, exhausted budget, uninitialized operand,
invalid cursor or helper rejection. A native instruction consumes one unit; block
entry phi and its first instruction share one unit as in interpreted advance.
A handoff leaves the boundary instruction unconsumed, so the common C++ owner
consumes it exactly once. Cursor stores precede each failure-capable operation.
Initial entry selects a checked block/instruction table; internal branches go
directly to emitted block entry, preserving predecessor. Phi helpers retain
simultaneous staging. Initialized flags are checked before reads and committed
only after successful stores. Function identities use the common validating
reference helper. Plain copies preserve all words, including zero-width values.

All effectful instructions and return/await terminators hand off to the existing
semantic owner after lease retirement. No collection, external effect or source
callback runs in generated code. Helpers return explicit status and cannot unwind
through generated frames. A captured C++ exception propagates after the lease.
Executable preparation, relocation, W^X copy and CFI registration complete before
any catalog publication. The owner cannot retire while an activation retains it.

Required checks include every quantum in phi loops, shuffled block IDs, signed
comparison and wrapping arithmetic, multiword/zero-width copies, reference
rejection/exception, malformed cursor, GC root visibility after exit and generation
mismatch. Actual machine execution is a correctness checkpoint; performance
acceptance still requires ordinary source/artifact application integration.

## Ordinary product integration candidate

`ComponentExecutionSession` admits one immutable executable catalog before source
effects on the qualified macOS ARM64 build. Root/initializer, synchronous child,
asynchronous child and native callback activation factories all receive that same
owner. The guarded Zig product and independent CMake product recipes select this
owner for that port through the ordinary product build. There is no application
recognizer, prepared entry, benchmark environment selector or legacy-frame bridge.
Other platforms have not passed this emitter's acceptance.

The focused actual-machine regression passed. Differential phi-loop tests compare
values/initialization, boundary actions, instruction positions, results and consumed
steps for each quantum 1–24; they do not directly expose every private POD cursor
field. Malformed block/instruction, zero budget, uninitialized operand, mismatched
code generation, owner retention and a real `_Unwind_Backtrace` from a validating
helper also pass. Broader CMake native sanitizer and product checks remain separate
from the root Zig sanitizer path, which currently rejects direct-owner sanitizers.
No sanitized ordinary CLI acceptance is asserted.

Current correctness evidence:

- [Machine/reference differential checks](../plan/evidence/component-baseline-machine-final-regression-1791587894001417000/validation.json) (unavailable).
- [Ten normal targets](../plan/evidence/component-baseline-product-regression-1791587971638128000/validation.json) (unavailable), [ten CMake sanitizer targets](../plan/evidence/component-baseline-product-sanitized-1791587971638489000/validation.json) (unavailable).
- [Ordinary CLI](../plan/evidence/component-baseline-product-cli-1791587971641234000/validation.json) (unavailable), [review disposition](../plan/evidence/component-baseline-product-cli-1791587971641234000/review-disposition.json) (unavailable).

## Paired intervention result and next priority

The ordinary ARM64 source median is 0.380886 ms CPU/valid response
(0.379631–0.388482), paired Node 0.028445 ms: 13.39×. CPU falls 4.56% against
the immediately preceding invocation-boundary version; the older literal checkpoint
comparison is only 2.23%, with overlapping ranges. The product path and response
contract are identical, all three 15-second rounds per lane are independently
replayed, and no profile environment is enabled. Startup ranges overlap; no true
cold-start improvement is established.

This rejects treating scalar decode/dispatch as a sufficient explanation of the
remaining gap. Post-integration counts retain approximately 3147 advance invocations
per valid response. The phase named `scalar` is the whole advance call, not an
arithmetic instruction census. Every pure literal/record/Host stop still passes
through the kernel and repeated completion/collection checks. The next substantive
work is the [synchronous ownership and execution-granularity redesign](vj-synchronous-execution-granularity-2026-10-10.md),
including removal of native handoff through reference execution. Complete remaining
CPU attribution and numerical benefit are not yet proven.

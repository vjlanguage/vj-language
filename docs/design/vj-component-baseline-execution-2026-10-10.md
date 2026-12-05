# Canonical Component Baseline Execution

Status: the macOS ARM64 canonical baseline and ordinary product integration are
implemented candidates. Broader correctness and paired performance checks passed for this candidate.
The observed CPU improvement is small and the full performance goal remains open.

## Current source and remaining evidence

The ordinary macOS ARM64 facade creates `ComponentProductSession` and one
`ComponentBaselineCode` catalog during component-kernel admission. All root,
child and callback activations use that catalog. `ComponentActivation::advance`
executes scalar operations, canonical copies, phi and CFG branches as machine code,
then hands effectful instructions and return/await control to the existing C++
semantic owner after releasing its frame lease. Other ports retain the reference
executor and have not passed this new emitter's acceptance. The product path does
not select the historical `CompiledContinuationOwner` or its one-word frame ABI.

The last paired checkpoint before native integration costs 0.399076 ms CPU per valid source
response; paired Node costs 0.028409 ms (14.05×). The earlier literal-owner
checkpoint was 0.389556 ms (13.69×). Canonical frame borrowing removed
10.58% of its predecessor CPU; runtime literal ownership then removed 4.92%.
Neither explains the dominant remaining gap. The older coalesced function
profile ranks decodeEvent, durationNumber and aggregate, but that diagnostic
predates these two changes and is not current uninstrumented cost attribution.
See the [current scoreboard](../plan/vj-mainstream-performance-scoreboard-2026-09-26.md)
for exact generations, absolute values, ranges and evidence limits.

Before implementation, quantify decoded instruction/transfer/call work and frame
cost in these functions, and compare the mechanisms below. A profile showing a
function name alone cannot prove that native compilation resolves its entire cost.

## Mechanism comparison

| Mechanism | What it removes | Tradeoff / decision |
| --- | --- | --- |
| Compact predecoded word interpreter | Repeated operand/range decoding and generic scalar publication | Lower portability cost; still pays dispatch, function/frame and builtin execution costs. Measure as a general candidate, not a function special case |
| Direct baseline compiler over admitted component instructions | Dispatch/operand decoding; uses frozen multiword offsets and source types | Preferred architecture candidate. Requires executable ownership, exact cursor/budget/root maps and architecture ports; payoff remains unmeasured |
| Optimizing compiler first | Can additionally inline calls and fold local data flow | Higher compile/startup/verification cost. Defer until baseline execution and source-state evidence justify it |

[V8's Sparkplug design](https://v8.dev/blog/sparkplug) compiles already resolved
bytecode directly, keeps compatible frames, and shares builtin semantics rather
than constructing another optimizing IR. The applicable mechanism is moving
immutable decoding and static layout decisions out of repeated execution. VJ's
fully checked types can also make producer representations explicit. This does
not authorize removing dynamic array bounds, native capability checks, foreign
input validation, task lifecycle rules or failure propagation.

## Required common execution contract

- The sole managed storage is the existing canonical component frame, including
  multiword records, tagged alternatives and zero-width values. Native code must
  not introduce boxed mirrors, per-variable one-word aliases or a conversion bridge
  to an older Function/continuation owner.
- A physical frame borrow pins its registered token, immutable program generation,
  exact reference authority, stable word/initialization/scratch spans and executable
  allocation. The owner serializes execution. Foreign, busy, collecting, retired
  or mismatched frames cannot enter it.
- No source callback, collection, scheduling or external effect occurs while that
  physical borrow is active. Before a boundary, generated execution publishes its
  canonical cursor and initialized values, releases the borrow, then calls the
  existing logical effect/scheduling owner. Resumption uses that same frame.
- Static producer stores may follow admitted offsets and types. Untrusted inputs,
  dynamic indices, indirect function signatures and concrete resource capabilities
  retain their required checks. Parallel phi transfer remains simultaneous.
- A turn consumes the same bounded language-instruction budget. Branches, calls,
  awaits, returns, faults and root liveness have exact source instruction mappings.
  A hot loop cannot monopolize the owner or skip an observable cancellation point.
- Executable memory has a private preparation phase and platform W^X publication.
  Compilation failure publishes no entry. No code address can outlive its executable
  owner or cross program generations. Kernel close retires all active work before
  executable storage can be released.
- Source validation covers the complete transitive static graph before user-visible
  effects. Compilation policy is a normal product mechanism, not a prepared app,
  workload recognizer or alternate benchmark entry.

## Build order and acceptance

1. Authenticate the remaining function/transfer/call costs and establish the
   candidate comparison on the same ordinary application and response contract.
2. Define and verify the physical multiword borrow, cursor, budget and root-map ABI
   independently of machine emission. Exercise rejection, failure and retirement.
3. Implement a general admitted instruction/CFG lowering over that ABI. Reuse
   executable-memory infrastructure only when it satisfies this ownership contract;
   do not preserve the older value ABI through permanent adapters.
4. Cover arithmetic limits, Bool and Float bit patterns, multiword/zero-width locals,
   phi loops, direct/indirect calls, captures, globals, native Hosts, Tasks, async
   cancellation, GC and code/frame lifetime with normal and sanitizer checks.
5. Integrate the complete representative application through the ordinary facade.
   Compare fresh source/artifact startup, first response, CPU, throughput, p95 and
   RSS against the predecessor and Node, with independently replayed responses.
   Correctness-only or isolated emission tests provide no goal performance score.

Expected direction is less execution decoding/publication CPU. Compilation time,
code RSS and lifecycle complexity can offset gains; no speedup or Node parity is
predicted without a complete product comparison. This is a core execution change
for backend and automation workloads. A shared frame/semantic boundary makes agent
inspection and repair more tractable, but ports and precise GC/budget integration
are material costs. The original language goal and all unknown gates remain open.

## Current attribution and next implementation boundary

Two repeated runs at each phase-sampling period (128 and 1024) retain the same
region order: activation advance is larger than the Host/String boundary or
managed-call/return phases. Raw advance estimates are 0.434–0.450 ms per valid
response; subtracting one median clock-read cost as a sensitivity gives
0.173–0.189 ms. Raw estimates include measurement overhead and can exceed actual
server CPU. These are overlapping diagnostic models, not precise CPU shares.
The sparse controls show approximately 6.75–7.66% CPU perturbation. Rare GC and
other low-count phase samples cannot establish a reliable ranking.

The [authenticated attribution comparison](../plan/evidence/component-sampled-phase-sparse-diagnostic-1791585351153191000/attribution-comparison.json) (unavailable)
therefore supports comparing a general baseline execution owner. It does not
prove that bytecode dispatch alone explains all remaining CPU. Advance also
performs operand/range lookup, initialization checks, local moves and CFG control
flow. Keep these costs explicit in the implementation comparison; do not start
with frame pooling, a JSON rewrite or another literal optimization based only on
frequency. Native sampling failed for both VJ and an independent Python process;
its missing stacks are not replaced by invented native attribution.

The next implementation must define a private canonical-frame native invocation
ABI before machine emission. Use POD input/output records with explicit storage,
initialization flags, cursor, predecessor, remaining budget and stop reason.
Authenticate the exact program, layout, frame token and reference authority at
entry; no generated entry can escape its executable owner. Static offsets come
from the admitted layout, not a second frame representation or legacy value ABI.
Keep simultaneous phi staging and concrete source-to-machine cursor mappings.

C++ exceptions must not unwind through generated frames. Trusted helper failures
are encoded at the native boundary; exception propagation occurs only after
returning to the C++ owner and retiring the physical frame borrow. Verify OOM and
validator exceptions explicitly. Collection, suspension, source callbacks and
external effects occur only after canonical state is published and the borrow
is released. Code publication must obey platform W^X rules with exact executable
lifetime. No speedup, full native integration or retirement of the reference
interpreter is claimed before representative semantic and ordinary-product gates.

## Invocation implementation checkpoint

The canonical storage pointers, common cursor and private no-unwind helper
boundary are now implemented and tested; see the
[native invocation contract](vj-component-native-invocation-2026-10-10.md).
Ordinary interpretation still uses direct C++ operations and the shared guarded
frame lease. Budget/exit records, executable ownership and ARM64 machine lowering are now
implemented. Ordinary macOS ARM64 product selection is enabled for the candidate;
its paired result is not yet available.
The latest paired comparison shows a 2.44% CPU regression against the literal
checkpoint; this implementation cannot be claimed as a goal performance gain.
The next substantive intervention must implement and validate general execution
lowering rather than infer a native benefit from ABI correctness tests.

## Machine and product correctness checkpoint

The ARM64 candidate passes two focused actual-machine/reference targets, then ten
normal and ten independent CMake ASan/UBSan targets. Normal product CLI checks
cover fifteen source/build/artifact operations and startup rejection of an invalid
uncalled body. These checks include HTTP service execution, Host operations,
global state, registered frames and product-owner lifecycle. Exact normal/sanitizer
CLI evidence layers remain separate: the root Zig sanitizer product build is not
qualified. The machine fixture additionally verifies quantum 1–24, shuffled block
serialization, phi swaps, failed initialization, code generation mismatch, owner
retention and actual native stack unwinding from the reference validator.

The initial lowering eagerly compiles the admitted catalog before effects. This
policy exposes compile time/code memory directly in normal source and artifact
startup measurements; no startup cache or app preparation hides its cost. A lazy
policy may be compared later only if measured admission cost justifies its added
lifecycle complexity. Broader language, platform and release gates remain open.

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

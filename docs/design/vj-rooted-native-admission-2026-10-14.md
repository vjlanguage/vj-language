# Rooted native execution and borrowed call proofs

Date: 2026-10-14. Status: implemented and verified by scoped product/workload gates.

## Confirmed root cause

The canonical-literal diagnostic reports zero native runs for a literal-bearing
function despite a published baseline owner and feedback beyond promotion.
`finalize_native_admission` and the first frame turn both use
`native_direct_call_eligible`, the whole-body proof for borrowed direct calls.
That proof forbids allocation and reference-producing operations because a
borrowed callee has no independently resumable scheduler cursor. It incorrectly
owns the admission decision for an already rooted, resumable scheduler frame.

## Comparison and decision

[V8 Liftoff](https://v8.dev/blog/liftoff) describes baseline code operating over
validated function state and preserving consistent value locations at control
merges. It is a historical mechanism reference, not current performance evidence.
[LLVM statepoints](https://www.llvm.org/docs/Statepoints.html) make live reference
locations and continuation state explicit at collection boundaries. VJ currently
stores values in checked frame slots and prohibits collection during a borrow;
it does not need to import LLVM's relocating-pointer stack-map format for this
change.

A second whole-body eligibility cache would retain two overlapping owners and
transitive startup scans. Widening the shared borrowed proof would permit replay
after partial reference/effect publication. Instead, remove whole-body borrowed
admission from rooted frames. Frame binding, immutable checked plans, code-owner
identity and per-operation helpers already define their execution authority.
Retain the narrow borrowed proof/cache exclusively at borrowed call boundaries.
One checked cursor is the continuation across native and typed-slot execution.

## Boundaries and invariants

- A scheduler frame retains its checked program, function plan, source body,
  slot layout and roots. Every native tier retains that same program identity.
  Promotion feedback selects code; it does not waive those binding checks.
- The native cursor commits only completed instructions. Handoff retains the
  current uncommitted instruction, block/predecessor/entry state, initialized
  flags and slots. Resume the existing typed loop at that cursor, including
  scalar operations, lazy call-site publication and unsupported terminators.
  Remove duplicated native-handoff Effect/call dispatch that currently treats
  every unsupported instruction as an effect.
- Native helpers are serialized and noncollecting. Literal misses use bounded
  demand and hand off before allocating when capacity is unavailable. Realized
  literals stay rooted. Other allocating operations keep the managed boundary.
- Nonallocating batches in a rooted frame may publish checked reference results;
  the same checked value access authenticates each result. Borrowed call proofs
  retain their restriction; rooted permission never enters that cache.
- Native/managed host calls execute once. Unsupported means no committed effect;
  failed execution/exception propagates as failure, not speculative replay.
  Call activation preserves the caller's committed prefix and managed child.
- Collection happens only after the scheduler turn/borrow ends, with the same
  frame roots and existing capacity retry budget. Yield, await, cancellation and
  shutdown retain their existing owners and instruction budget.
- Remove the cold finalizer and its callers. Do not add another selector, public
  preparation mode, compatibility adapter or independent runtime. Borrowed proof
  caches remain per exact checked generation and are populated at call use.
- Metadata allocation failures, invalid code owners and helper errors remain
  terminal failures under the scheduler; unsupported native code remains a
  checked fallback. No background compilation thread receives runtime handles.

## Migration and acceptance

First authenticate the preceding zero-native diagnostic and test a capacity miss
with baseline feedback. Implement the authority separation and reuse the typed
cursor for handoff. Tests must prove native execution through diagnostic counters,
not merely presence of a baseline catalog. Validate cold literal handoff/GC retry,
cached hits at capacity, unsupported scalar continuation after committed effects,
reference batches, direct-call and lazy-call-site fallback, asynchronous child
completion, and shutdown. Review root and borrowed lifetime boundaries.

Run ReleaseFast and ReleaseSafe active product tests, scheduler/GC gates,
compiler/product owners, middleware and complete Blog GA. Reacquire independent
ordinary source/artifact startup and use validated representative application
requests for diagnostic execution coverage. No Node comparisons until complete
replacement correctness passes. All full performance acceptance metrics remain
unknown; expected sustained improvement is unquantified.

This runtime-core change makes native promotion usable for backend/automation
functions with references and gives agents one resumable frame contract. It
removes overlapping cold admission and duplicate handoff dispatch. It does not
claim all JIT/trace/AOT or language acceptance from these scoped tests.

## Uncommitted instruction budget

Review identified missing refunds in emitter host/indirect/closure/global helper
handoffs. A declined helper had consumed the last quantum unit, preventing typed
resume and repeating the same cursor forever at quantum one. The declined-host
regression reproduces this within sixty-four bounded turns. Refund only the
uncommitted helper debit before Handoff; successful instructions keep their
charge. Direct calls already own a separate budget contract and are unchanged.
Increment the native emitter version so old images with the incompatible budget
contract are rejected and use authenticated checked-program fallback. Rebuild
fresh artifacts and verify old-image rejection and the one-step regression.

## Verified scope

Final Fast/Safe active product tests pass, including a declined-host quantum-one
regression, a global update followed by unsupported IntToFloat continuation,
real stale-image version rejection, and native literal capacity/collection
recovery. Native diagnostics prove 34 runs and one String-constant handoff in
the capacity fixture, 24 runs with twelve IntToFloat handoffs in the converted
counter, and a declined host handoff delivered within the bounded one-step
quantum test. Presence of a code catalog is no longer used as native execution
proof. Review found no remaining scoped issues; static analyzers are unavailable.

Scheduler/GC Safe gates, compiler/product-owner checks, middleware and complete
Blog GA pass. Sixty-five real Blog responses (readiness plus thirty-two health
and thirty-two public-post requests) validate status, complete JSON bodies,
request IDs, required headers and an unchanged logical database. SIGTERM exits
zero. The diagnostic ordinary source run uses one explicit non-secret `.env`
file and records 13,879 native runs and 8,752 handoffs. Profiling excludes every
performance score; these counts prove exercised execution, not throughput or
CPU acceptance. All data/source/configuration identities are retained.

The next confirmed source call boundary is distinct from rooted frame admission:
DirectSite construction sets `native_activation_candidate` only in image
hydration, so source call sites permanently publish Managed for synchronous
calls, even after their target materializes. This run records 3,242 Managed
dispatches, zero NativeSynchronous dispatches and 5,206 direct-call handoffs.
Another 1,964 direct rejects record target-plan admission reason two and require
separate attribution. Do not erase that classification guard without defining
a generation-owned publication for borrowed-call transfer/capability facts.
Full tier/language/performance acceptance remains open.

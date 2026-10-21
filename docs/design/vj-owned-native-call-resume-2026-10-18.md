# Owned native call continuations and shared instruction budget

Date: 2026-10-18. Status: invariants before implementation.

## Baseline and owning causes

Current producer6593a2146aa73c53cc501ee95e51ab623ea2778cfbcd795f9d00721d1b415afe
has actual borrowed machine calls and callee feedback but retains an unowned
NativeActivation vector. A callee Yield/Handoff discards its local words/cursor
and may restart through a new checked frame. CALL_DIRECT neither debits its own
instruction nor stores x24 into ComponentNativeControl.remaining before its C++
helper. Only Success reloads helper remaining; other exits overwrite helper work
with stale x24 in the epilogue. This breaks one shared quantum across calls.
CALL_INDIRECT debits its call but also lacks explicit helper budget synchronization.
These are source-attributed protocol defects; quantify baseline using maintained
actual native helper and scheduler tests, not CPU benchmark scores.

V8 uses interpreter-compatible native frames to keep transitions representable:
https://v8.dev/blog/sparkplug . LLVM statepoints require explicit representation of
live managed values at control transfers: https://llvm.org/docs/Statepoints.html .
VJ uses its existing checked frame/root owner; it does not adopt LLVM's GC scheme.

## Alternatives and selected implementation

Charging discarded speculative work alone keeps cursor replay. Copying an
activation into a frame after native execution may allocate/fail after progress.
Disabling native calls or retaining private instruction interpreters would change
the intended architecture. Instead admit one existing checked child frame before
executing its machine entry; borrow those exact slots synchronously. A completed
call publishes Return through finish_call and continues native caller inline.
Yield/Handoff retains that frame and exact native cursor for the ordinary checked
loop/scheduler. No extra queue hop, replay, duplicated frame representation or VM.

## Boundaries, invariants, failure and lifetime

- Admission uses the existing authenticated direct site, parameter transfer and
  Incoming edge. Strict borrowed-callee proof remains byte-identical; no added
  whole-function eligibility gate for rooted frames and no widened effects.
- Failed pre-entry storage admission may decline to the existing managed boundary.
  Allocation exceptions retain original typed OOM settlement. After child admission
  or executed work there is no speculative retry from the start of that callee.
- Frame metadata/word lifetime is scheduler-owned from entry. The native span and
  helper context are lexical borrows only. Root enumeration uses existing frame
  records; retire the separate NativeActivation pool and its root traversal.
- Preserve child block/instruction/predecessor/entered fields, checked flags/locals,
  package identity, Incoming edge, plan/body owner and exactly-once entry feedback.
  A resumed child does not resample entry. Completed work feeds its target.
- Native Return marks the child returned/pending Return, ends word borrow and
  commits via finish_call once. Failed/exceptional machine exits fail the owned
  job; cancellation unwinds the same child and parent through existing scheduler.
- Before direct/indirect helper entry charge one instruction and publish x24.
  Reload helper remaining immediately on every returned status. Refund the call
  unit only for pre-entry Handoff, where the checked loop will own that instruction.
  CallActivation keeps the debit and resumes the existing deepest child; Continue
  with no remaining budget yields without executing another instruction.
- No arbitrary native register/word borrow survives a scheduler, GC or host turn.
  OOM after admission cannot create a second successful call or replay effects.
- Publication locks, async fusion, scheduling and generation retirement stay on
  their existing owners. Catalog pinning remains lexical. Native emitter revision
  becomes4 so revision3 code cannot use the corrected control protocol.
- Diagnostic v5 borrowed counters now describe inline machine segments on owned
  child frames; they overlap parent budget and are not additional global work.
  Rooted continuation segments stay separate. Counters are not CPU instructions.

## Acceptance before implementation

Maintained raw machine tests require helper-visible remaining29 after two prefix
instructions and CALL_DIRECT from budget32; consuming3 must leave26 on partial/
failed exits, and25 after successful caller Return. Preserve the first red result.
Scheduler tests execute two multiplySix calls: typed/baseline/JIT/trace/AOT must
all conserve13 checked units. Quantum9 must yield, then quantum1 resumes to42
without replay. The trace lane additionally needs a complete three-instruction
trace prefix: its initial quantum is11, leaving the second child's Return for
the next turn. Require actual target tier/trace counts, not just code publication.
Verify independent peer/cancel and native image revision rejection.
Keep existing GC/reference roots, initializer effects, OOM rollback, global commits,
lazy calls and promotion tests. Run guarded Fast/Safe prelude/product/database/GC/
scheduler/profile, import78, initializer30, authority10, actual promotion6,
ordinary240, separate diagnostic240 and computation9/42 on final producer.
Keep all failed acquisitions/products and authenticated inputs. No new Node
comparison until complete replacement correctness; G8/R4/I4/C12/P6 stay fixed.

Benefit is bounded backend/automation scheduling and recoverable real machine calls.
Placement is common job frame/call ABI and emitter. Maintenance removes a second
storage/root model. Additional frame admission may change cost; numeric startup,
throughput, latency, CPU and memory improvement remains unknown. Passing this scope
does not establish every tier/effect/GC/failure or full language acceptance.

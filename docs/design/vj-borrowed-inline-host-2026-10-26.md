# One native inline host dispatch contract

Status: boundary recorded before implementation, 2026-10-26.

## Baseline and owning defect

The current5cd source service diagnostic validates40 Express and94 Blog responses,
with migration, worker and clean retirement. It records76 Express and1,023 Blog
borrowed machine `HostDeferred` exits. Inclusive native-call CPU is8.74ms and
149.48ms respectively; these overlapping instrumented scopes are attribution,
not uninstrumented speedup or disjoint CPU shares.

Callee admission already requires the checked inline host owner for CALL_HOST.
Rooted native callbacks invoke that owner for Boundary host plans. Borrowed
callbacks instead ask the aggregate kernel owner, which rejects Boundary plans.
Thus admitted JSON, URL, clock and other host wrappers immediately hand off and
repeat entry through the rooted continuation. Missing callback capability is
the root cause; the scheduler effect protocol is not being replaced.

## Comparison and decision

[V8 Sparkplug](https://v8.dev/blog/sparkplug#defer-to-builtins) shares interpreter
builtins rather than duplicating semantics. Its [baseline implementation](https://raw.githubusercontent.com/v8/v8/main/src/baseline/baseline-compiler.cc)
implements VisitCallRuntime through the common runtime call mechanism.
[LLVM safepoint semantics](https://llvm.org/docs/Statepoints.html#safepoint-semantics-verification)
require explicit pointer validity across collection boundaries. VJ keeps checked
slots and bounded noncollecting host publication rather than adding relocation
or a second host executor.

Extract the rooted inline dispatch into one private frame-owner helper. Both
rooted and borrowed callbacks use it after authenticating the exact operation,
body, plan and cursor. Keep the existing module capability predicate and host
owner's complete/unsupported/failed contract. Do not add an eligibility cache,
ABI entry, selector, package format or new runtime. This restores the capability
already admitted, rather than expanding which host effects are permitted.

## Invariants, lifetimes and failures

- A borrowed native activation remains the same registered checked frame. Its
  plan/body and storage remain pinned, on the job owner thread, for the lexical
  callback. The operation pointer, function, instruction and cursor must match.
- The existing inline host owner alone validates the host identity, arguments,
  publication capacity, task submission and cancellation. It cannot collect or
  suspend while native views remain borrowed; Unsupported preserves the same
  uncommitted cursor for scheduler collection, effect submission or retry.
- Completed commits once and records one native host completion and inline
  effect. Failed is rejected; exceptions use the existing captured exception
  channel. No retry after a completed side effect and no prefix replay.
- The emitter owns budget reservation/refund and cursor advancement. Nested
  borrowed counters remain included in the rooted budget exactly once. The
  helper does not charge instruction budgets or create scheduler frames.
- Truly deferred effects retain their scheduler owner and shutdown/cancellation
  protocol. Publication, invalidation, roots and deoptimization are unchanged.
- Linux x86 evidence never qualifies ARM or physical x86 performance.

## Migration and acceptance

First strengthen the real promoted nested clock fixture: result77, exactly one
physical effect per invocation, borrowed native progress and zero HostDeferred
when the existing inline owner accepts. Retain the pre-fix failing run. Verify
Unsupported retry, effect fallback, failed publication and thrown exceptions;
retain existing reference-result/GC, one-step quantum and cancellation checks.

Then extract the shared helper and use it from both callbacks. Run guarded
product/native-cursor/code-memory/compiler targets and the same source service
profile, followed by source/program/AOT correctness. Freeze the new producer and
source identities; prior producer evidence becomes historical. No Node comparison
is allowed until its independent runtime admission and complete gate pass.

Backend benefit is fewer continuation transitions for ordinary service host
wrappers. Agent benefit is one dispatch contract to inspect. Placement is the
core frame owner; complexity is reduced by removing duplicate host dispatch.
Runtime speedup, Node ratios,95% intervals and overall completion remain unknown
until applicable equivalent measurements exist.

## Failure-retirement discovery

The added borrowed Failed/throw control exposed an existing lifecycle mismatch:
terminal execution marks a caller Failed while its pending incoming-call epoch
still authenticates the live child. Scheduler shutdown calls cancel_call, whose
preflight only accepts a Calling issuer, so the same owned edge cannot retire.

Cancellation must recognize Calling or Failed issuers while retaining exact
parent handle, adjacent child position and pending epoch equality for every
edge before mutation. The phase reports execution status; the edge and epoch
remain call ownership. Cleanup deferral, child producer settlement and scope
cancellation retain their existing owners. No invalid/missing edge or stale
epoch becomes eligible. The new nested Failed/throw tests must close the real
scheduler after one host attempt and no result publication; weakening those
assertions is not an acceptance strategy.

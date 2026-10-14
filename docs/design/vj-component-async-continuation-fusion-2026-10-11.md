# Async Continuation Fusion Boundary

## Status

Design decision for the next component-runtime implementation. No performance
claim follows from this document.

## Evidence

The current component diagnostic acquisition used the ordinary checked-program
Blog path with 5,000 validated responses at concurrency 16. After inline child
execution, `Await` boundaries fell from 18,354 to 1,673 while `Return`
boundaries remained at 21,700. This separates two costs:

- most ready child tasks were previously paying a separate scheduler admission
  and resumption boundary;
- the remaining return cost is repeated frame completion for language-level
  wrappers, while the remaining awaits are the subset that reaches a real
  external pending task.

The acquisition is diagnostic and instrumented. It identifies the owner and
boundary shape; it is not a Node.js comparison.

## Root cause

The checked program currently represents a call, an async child task, its
settlement, and the parent continuation as separate executable boundaries even
when the compiler has already proved that the child result is consumed only by
the parent's immediate `await` or terminal return. The scheduler then performs
frame authentication, task publication, parent suspension, child completion,
result transfer, and parent resumption as distinct protocol steps.

This protocol is required for an external wait, cancellation, failure, or an
escaping task. It is unnecessary for a statically proven local continuation
whose child remains owned by the same root and cannot be observed before its
result is consumed.

## Decision

Add a checked continuation-fusion classification to the executable program.
The classification is an immutable fact of the checked CFG, not a runtime name
or benchmark selector. A site is fusible only when all of the following hold:

1. the target is an admitted direct asynchronous function in the same checked
   program;
2. the call result has exactly one consumer, an immediate `await` or terminal
   return in the caller;
3. no closure, task value, alias, global, host effect, or indirect call can
   observe the child before that consumer;
4. the caller and child share the same `ComponentExecutionTiers`, task store,
   root owner, module state, cancellation owner, and shutdown owner;
5. the result shape and error channel are identical at the fused edge;
6. the checked lifetime proof keeps every argument, intermediate value, and
   child root live until the consumer commits;
7. the site has a rollback path that restores the ordinary pending-task
   protocol before any externally visible effect.

The fused operation runs the child in the caller's execution turn. On child
completion it transfers the result directly to the consumer and removes the
intermediate task notification and parent resumption. On an external pending
operation, allocation failure, cancellation, failure, escaping task, or
shutdown request it publishes the normal task and continuation state and
returns through the existing scheduler boundary.

## Invariants

- The child still has a distinct frame and root owner; fusion changes scheduling
  and completion timing, not object identity or lifetime authority.
- A fused child cannot be watched, cancelled, or observed independently before
  the consumer commits.
- Failure and cancellation settle exactly once through the existing producer
  owner. No fallback may settle both the fused and ordinary task.
- GC sees the caller frame, child frame, arguments, result, and pending host
  values through one root snapshot at every allocation checkpoint.
- Shutdown interrupts a fused turn at the same external cancellation boundary
  as an ordinary turn.
- A stale program, tier owner, module owner, or generation rejects fusion and
  uses the ordinary protocol.

## Implementation order

1. Add the classification to checked direct-call sites and reject malformed
   classifications during program admission.
2. Add one frame operation that commits a fused child result or explicitly
   downgrades to the ordinary pending-task protocol before effects.
3. Integrate that operation into the component scheduler; do not add another
   scheduler or selector.
4. Cover success, external pending, failure, cancellation, GC allocation, stale
   generation, shutdown, and nested fused calls through the existing component
   product gates.
5. Reacquire the same diagnostic profile to verify boundary ownership, then run
   the ordinary source and artifact lanes only after correctness passes.

## Acceptance

The implementation is accepted only if the ordinary product path preserves
validated response bodies, headers, status, database effects, cancellation,
failure isolation, and clean shutdown. A reduced `Await` or `Return` count alone
does not establish a performance improvement; the unchanged equivalent
workload must show an uninstrumented improvement in CPU per valid response and
latency before the change is counted toward the VJ goal.

## First implementation step

`CheckedComponentProgram::DirectSite` now records the immutable
`continuation_fusion_candidate` fact during checked-program publication. The
classifier accepts only an asynchronous direct target whose call is the final
instruction of its block and whose result is the value of that block's suspend
terminator. The scheduler consumes the fact only when the child completed in
the same turn: it generates and completes the parent's ready await internally,
without publishing an intermediate notification boundary. Pending children,
failures, cancellation, and exhausted turn budgets retain the ordinary
protocol.

The guarded build, component product-owner check, and VJ Blog async route gate
pass with the classification present. The HTTP gate's transient initial curl
connection failures are startup polling output; the gate completed with its
source/program success, rejection isolation, and abort cleanup checks passing.

## Diagnostic reacquisition (2026-10-11)

The ordinary source lane was reacquired after the implementation with the same
5,000 validated responses and concurrency 16. The run recorded 1,673 `Await`
boundaries, zero `Yield` boundaries, and zero externally published `Return`
boundaries. The await count is unchanged from the earlier inline-child
diagnostic. Evidence is retained under
`../plan/evidence/async-continuation-fusion-20261011/`.

This result is useful negative evidence: the dominant health-route awaits are
direct database host Tasks in `healthResponse`, not language-level async child
calls. Completed-child fusion therefore does not apply to the dominant sample.
The scheduler change was not retained as a product optimization because the
same ordinary diagnostic showed no boundary-count improvement and no
uninstrumented performance improvement. The remaining root cause must be
measured at the direct external host wait and frame representation boundary.
No Node comparison or performance score is claimed.

The temporary scheduler experiment was removed after this result. Keeping an
unmeasured continuation state would add ownership and cancellation complexity
without advancing the accepted product path.

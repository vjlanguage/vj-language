# Structured Workflow IR Design

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

## Decision

The product Workflow IR is a structured program, not an unlabeled control-flow
graph. A workflow contains an ordered root block. Blocks contain ordered
operations. An operation owns its explicit child blocks and typed policy data.
This makes the compiler, runtime, persistence model, and future Canvas agree
on one execution contract without inferring semantics from edge insertion
order.

The existing graph-only `VjWorkflowIr` prototype is not a migration target. It
must be replaced before any public workflow release; no compatibility adapter
or dual runtime will be maintained.

## Implementation evidence

The replacement ABI is implemented in `include/vj/workflow.hpp` and
`src/workflow/ir/workflow_ir.cpp` as ABI version 2. `bash
scripts/workflow/tests/infrastructure/source/ir.sh` passed on 2026-07-19 and covers valid nested
controls, every operation kind's shape rules, duplicate operation ownership,
invalid conditional structure, reachability, and incompatible ABI rejection.
The graph-only ABI and local graph runtime have been deleted. A structured
block-frame runtime remains the next implementation task.

The first structured runtime subset is implemented in
`include/vj/workflow_runtime.hpp` and
`src/workflow/runtime/structured_runtime.cpp`. It deep-copies a validated IR,
executes ordered blocks, evaluates `If` through an explicit callback, and runs
`Parallel` branches on separate threads before joining every branch. `bash
scripts/tests/test_structured_workflow_runtime.sh` and `bash
scripts/workflow/tests/infrastructure/source/ir.sh` passed on 2026-07-19. `ForEach` also executes as
a bounded local frame: the enumerator returns an item count, each body
invocation receives an explicit iteration index, and the runtime starts no
more than the operation's required `numeric_value` workers at once. The focused
test proves five items execute with a configured and observed concurrency limit
of two. Item values remain runtime-owned and are not placed in the IR. The
single-path frame stack now also registers `Wait` and `AwaitEvent`, exposes the
exact pending operation ID, rejects stale resume IDs, and resumes the retained
frame exactly once. A single-path `Timeout` now registers its deadline before
entering its body; normal completion cancels that registration, while expiry
cancels the pending wait/event subscription, discards the body frames, and
runs only the typed timeout block. This first implementation is in-memory
only. A `Parallel` whose children contain only `task`, `if`, `wait`, or
`awaitEvent` now owns cooperative child-frame stacks and multiple pending IDs;
it joins only after every child resumes and completes. `ForEach` supports the
same direct child subset through bounded cooperative iteration slots: a
completed slot starts the next item only when it no longer has a pending
subscription. The existing threaded paths remain for non-suspending parallel
and forEach work. Child timeout and all other suspending child-control shapes
remain fail-closed until their durable execution semantics exist. `Retry`
executes a
non-suspending body for at most its
required `numeric_value` total attempts and exposes each failed attempt to a
runtime scheduler callback. The current IR has no serialized backoff or retry
predicate yet, so durable delayed retry and suspended-body retry are not
claimed. `Try` executes a non-suspending body, uses the first ordered catch as
the deterministic fallback for an untyped local failure, and always executes
its finally block. Typed catch matching remains deferred until the error ABI
exists. `Cancel` terminates the current local root execution after notifying
the host and cancels every active local wait, event, and timeout registration.
The runtime callback contract also has an explicit `max_worker_count`: it
bounds threaded non-suspending `Parallel` work and caps the effective ForEach
window below its IR concurrency limit when necessary.

## Canonical model

```text
WorkflowProgram(version, rootBlock)
  Block(id, ordered operations)
    Task(name, input binding)
    If(selector, thenBlock, elseBlock)
    ForEach(iterable binding, item binding, bodyBlock)
    Parallel(branchBlocks, join policy)
    Wait(signal/deadline policy)
    AwaitEvent(subscription policy)
    Timeout(duration, bodyBlock, onTimeoutBlock)
    Retry(policy, bodyBlock)
    Try(tryBlock, catchBlocks, finallyBlock)
    Cancel(scope)
    Subworkflow(reference, input/output mapping)
```

`sequence` is the ordered operation list of a block; it is not a separate
branching convention. `joinAll` is the default join policy of `Parallel` and
is represented on the operation itself, not by a guessed graph merge node.

## Typed control data

Every operation has an immutable ID, a source range, and a kind. Kind-specific
payload is explicit:

- `If`: selector binding and required then/else block IDs.
- `ForEach`: iterable binding, item binding, required bounded concurrency
  limit, and required body block ID.
- `Parallel`: an ordered list of branch block IDs and a join policy.
- `Wait` and `AwaitEvent`: durable key, correlation binding, and optional
  deadline policy.
- `Timeout`: duration plus required body and timeout-handler block IDs.
- `Retry`: max attempts, backoff policy, retry predicate, and required body
  block ID.
- `Try`: required body, zero or more ordered catch blocks, and optional finally
  block. Typed catch selectors and error payloads require a later error ABI.
- `Cancel`: explicitly named cancellation intent. The first local runtime
  applies it only to the current root execution; child-instance and remote
  targets require orchestrator-owned scope records.

Bindings are compiler-resolved symbolic references in IR. Runtime values,
serialized payloads, secrets, and connector handles are not stored in the IR.

## Validation invariants

1. Program and operation ABI versions match exactly.
2. All IDs are unique within their owning namespace.
3. A block has one owner except the root block; child-block references are
   acyclic except through an explicit `ForEach` or retry execution frame.
4. Each operation provides exactly the payload required by its kind and no
   implicit edge-order meaning.
5. `Parallel` has at least two branches; branch order is stable.
6. `If` has both branches, which may be explicitly empty blocks.
7. Retry/timeout/catch policies are serializable and contain bounded values.
8. Source locations survive lowering so every validation/runtime diagnostic can
   point to VJ source.

## Compiler and runtime boundary

The parser produces VJ AST. Semantic analysis validates workflow declarations,
bindings, types, control scopes, and effect annotations. Only then does the
workflow compiler lower to this structured IR.

The local runtime executes a stack of block frames. A `Parallel` operation
creates child frames and waits according to its join policy. `ForEach`, retry,
and timeout create explicit persisted frame state rather than graph back-edges.
The runtime never reparses VJ and never consults Canvas layout state.

## Wait and event frame contract

`Wait` and `AwaitEvent` are explicit suspension operations. The local runtime
must retain a stack frame containing the current block, the operation index,
and the execution context; a callback registers the durable key externally and
the runtime exposes the pending operation ID. Resume accepts only that exact
operation ID, advances the retained frame once, and continues from the next
operation. An unknown or stale resume ID is rejected without advancing work.

The first suspension contract is implemented for a single structured execution
path and is verified by `bash scripts/tests/test_structured_workflow_runtime.sh`:
root `Wait` and nested-branch `AwaitEvent` both suspend, reject a stale resume,
and execute only their post-resume task after the exact ID is resumed. It is
in-memory registration only, not a durable timer or event store. Suspension
inside a `Parallel` child is supported only for the direct structured subset of
`task`, `if`, `wait`, and `awaitEvent`: each child retains its own frame stack,
the runtime exposes all pending IDs through indexed APIs, and the parent joins
only after every child completes. `ForEach`, child timeout, and unsupported
nested controls are recursively preflighted and rejected before threads, tasks,
item enumeration, or registrations begin; this prevents partial side effects
from an execution shape it cannot yet restore. A pending suspension now has a
runtime-generated `suspension_id`; `operation_id` is insufficient when multiple
forEach iterations suspend at the same source operation. The legacy
operation-ID resume API rejects ambiguity, while exact resume uses the
instance ID.

## Timeout frame contract

`Timeout` owns a body frame, a deadline registration, and an explicit timeout
handler block. The first local runtime requires registrar and cancellation
callbacks: a completed body cancels its deadline; an expired deadline cancels
any currently pending wait/event registration, removes the interrupted body
frames, and enters only the timeout handler. Expiry accepts only an active
timeout operation ID while the runtime is suspended. This avoids a stale timer
or late event advancing a canceled body. `bash
scripts/tests/test_structured_workflow_runtime.sh` verifies both timeout expiry from
a suspended body and deadline cancellation after normal body completion.

## Retry frame contract

`Retry` owns one typed body and a positive total-attempt limit. A body failure
is retried only while attempts remain; before the next attempt, the runtime
offers the failed attempt number to its retry scheduler callback. A scheduler
rejection or exhausted limit propagates failure to the enclosing frame. This
first local contract deliberately rejects body operations that suspend: without
durable attempt and side-effect records, replaying a suspended attempt would be
unsafe. `bash scripts/tests/test_structured_workflow_runtime.sh` proves success after
two failures with a three-attempt limit and failure after exhausting a
two-attempt limit.

## Try/catch/finally frame contract

The local runtime executes a `Try` body synchronously. On failure it executes
the first `CATCH` child in stable IR order, then executes the optional `FINALLY`
child exactly once. A successful catch permits the parent frame to continue; a
missing or failed catch propagates the original failure only after `FINALLY`
has run. This is an explicitly untyped fallback contract: the current task ABI
returns only success/failure, so it cannot yet select catches by error class or
preserve an error payload. Suspended body/catch/finally operations remain
rejected until durable frame and error records exist. `bash
scripts/tests/test_structured_workflow_runtime.sh` verifies both handled failure with
finally and unhandled failure after finally.

## Cancel frame contract

`Cancel` calls the host cancellation handler with its explicit target binding,
then terminates the current local root execution with `CANCELLED` status. The
same runtime cancellation API is available while a local execution is
suspended. Both paths cancel the pending wait/event registration, cancel every
active timeout, clear all frames, and reject later resume or timeout delivery.
The first implementation intentionally does not interpret the binding as a
remote workflow or child-instance identifier; those scopes require durable
orchestrator state. `bash scripts/tests/test_structured_workflow_runtime.sh` verifies
sequence termination and cancellation of a suspended timeout/wait pair.

## Canvas boundary

Canvas may render a structured operation as nodes and visual edges, but those
edges are a projection. Canvas edits compile to a lossless editable subset of
the structured model. It cannot redefine runtime scheduling, retry, exception,
or cancellation semantics.

## Replacement sequence

1. Replace the graph-only public ABI with the structured program/block/
   operation ABI and a validator.
2. Rewrite the local runtime around block frames; delete the graph-prototype
   runtime rather than retaining an adapter.
3. Add VJ AST and semantic lowering only after a concrete VJ workflow source
   contract is approved.
4. Add durable snapshots, timer/event stores, orchestrator, scheduler,
   executor, connectors, and observability in that order.

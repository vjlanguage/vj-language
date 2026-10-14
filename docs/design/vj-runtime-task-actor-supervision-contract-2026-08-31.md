# VJ task, actor, supervision, and recovery boundary contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](vj-agent-first-direction-2026-10-02.md) and [current source-state reference](vj-current-state-2026-10-02.md) for current entry points.

**Status:** Accepted for the current VM and native runtime surfaces —
2026-08-31

This document closes the task/actor ownership definition in
`VJ-RUNTIME-SUPERSET-P0-03`. It describes the ownership and failure boundaries
that are implemented today. It does not claim transparent task restart,
preemptive cancellation, actor syntax, or distributed supervision.

## Ownership map

| Resource | Owner | Transfer rule | Release/recovery boundary |
|---|---|---|---|
| VJ task record and handle | The admitting `VjVM`; the caller owns the observation handle | `std.task.spawn` registers the record in the owner-VM registry and queues it for that VM's owner pump. A handle is not valid from another VM. | `task.close` unregisters the handle and releases the future, closure, fiber, and task-owned option records. |
| Task future/result | Future reference holder, backed by the task record until close or runtime cleanup | Results and thrown values follow the async ownership hooks; waiting observes the future and does not transfer executor ownership. | Resolved, failed, or cancelled is terminal. A failed result is repeatably observable until the last future reference is released. |
| Owner pump and callback invocation | The owner `VjVM` thread | Only the owner pumps and invokes VJ closures. A non-owner pump cannot take the task queue. | VM teardown drains runtime records after task callbacks are no longer callable. |
| Generic executor queue | `VjAsyncExecutor` | Spawn is admitted only before shutdown. Queued task arguments are owned by the queue until execution or cancellation. | Shutdown cancels queued tasks and releases their arguments; running callbacks finish before executor destruction. |
| Mailbox/actor handle | The code that creates and explicitly closes the mailbox | `std.mailbox` transports scalar messages through an opaque handle; the internal CAF actor is an implementation detail, not a VJ actor object. | Close is terminal, clears pending messages, stops the backing actor, and makes send/receive/isMailbox fail closed. |

## Cancellation and shutdown

1. A pending future may make one atomic `PENDING → CANCELLED` transition.
   Once execution claims it (`RUNNING`), `cancel` returns false; VJ does not
   forcibly interrupt a running callback or fiber.
2. A bounded `waitFor` timeout is an observation result. It leaves the task
   pending/running and does not cancel it.
3. Executor shutdown closes admission, cancels queued work, and releases
   queued argument ownership. It waits for active execution; it does not
   discard a running callback halfway through its side effects.
4. `task.close` releases the caller's handle and removes it from the owner
   registry. It is not a hidden cancellation or supervisor operation. The
   runtime cleanup path remains responsible for any queued task record that
   has no remaining observation handle.

## Supervision and recovery

There is no implicit parent-child supervision tree. Spawning a task does not
make the parent task responsible for cancelling the child, and observing a
failure does not silently retry it. This prevents duplicate side effects from
being hidden behind a recovery-looking API.

The supported recovery protocol is explicit:

1. observe the terminal failed/cancelled result and preserve its original
   thrown value or cancellation state;
2. perform any application-specific compensation or cleanup owned by the
   caller;
3. create a new task or mailbox with an explicit input/state boundary; and
4. retain the new handle until its result is observed or the handle is closed.

For a mailbox, close/recreate is the recovery boundary. Messages already in a
closed mailbox are discarded and are not replayed by the runtime. Any replay,
deduplication, checkpoint, or side-effect compensation belongs to an explicit
application state owner; the CAF-backed mailbox does not pretend to provide
durable delivery.

Task failure is therefore a terminal result, not a request to restart the
callback. A recovery fixture must show a failed task being observed and a
separately spawned task succeeding; it must not count an automatic retry as
supervision evidence.

## Evidence and non-goals

The focused gate is
`scripts/checks/runtime/check_vj_task_actor_supervision_contract.py`. It checks
the owner registry and owner-pump anchors, runs the C++ async suite, proves
task success/failure/cancellation/timeout/close in both VM and native lanes,
proves explicit failure recovery in both lanes, and runs the CAF mailbox
positive and close/send-after-close negative fixture in both lanes.

This contract does not close durable workflow state, startup snapshotting,
distributed actors, preemptive cancellation, transparent retries, or a public
actor/channel syntax. Those remain separate P0-03 or later tasks.

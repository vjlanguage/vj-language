# VJ Task Error and Outcome Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-29
**Owner:** `VJLANG-LT-003`
**Status:** Complete for error-model scope; VJ-source integration is a downstream implementation gate
**Previous contract:** [VJ Public Task API Contract](vj-language-task-api-contract-2026-07-29.md)
**Related contract:** [VJ Error and Resource Contract](vj-language-error-resource-contract-2026-07-29.md)

This document defines how task outcomes cross the VJ task boundary. It does
not claim that `std.task` is implemented yet.

## 1. Outcome classes

| Outcome | Public task state | `wait` behavior | Ownership/source rule |
|---|---|---|---|
| Success | `Ready` | Return `T` | Retain the result until all task/result handles are released. |
| User failure | `Failed` | Rethrow the original VJ thrown value | Preserve its runtime type and VJ exception trace; do not convert it into a generic string. |
| Cancellation before start | `Cancelled` | Throw `TaskError { kind: Cancelled }` | The task body does not run; captured values are released after task references close. |
| Wait timeout | Unchanged underlying state | Throw `TaskError { kind: TimedOut }` from `waitFor` | Timeout does not cancel or release the underlying task. |
| Executor admission failure | No task is created | Throw `TaskError { kind: ExecutorClosed }` | No task argument or closure ownership is retained after rejection. |
| Queued work removed by shutdown | `Cancelled` | Throw `TaskError { kind: ProcessShutdown }` | Queued work is never started; running work is not forcibly interrupted. |
| Runtime/host executor failure | `Failed` | Throw `TaskError { kind: ExecutorFailed, cause }` | Preserve a native cause and source metadata when available; never fabricate a VJ source location. |

The task state describes the task. `TaskError` describes why a wait operation
did not return a value. A timeout is therefore not a terminal task state.

## 2. `TaskError`

The first public task module will expose a small library-owned error type:

```vj
enum TaskErrorKind {
    Cancelled,
    TimedOut,
    ExecutorClosed,
    ExecutorFailed,
    ProcessShutdown,
    InvalidHandle
}

struct TaskError {
    kind: TaskErrorKind,
    message: string,
    taskId: int,
    sourceFile: string?,
    sourceLine: int?,
    sourceColumn: int?,
    cause: any?
}
```

`TaskError` is reserved for the task/runtime boundary. An application error
returned by a task remains an ordinary VJ return value. An application
exception thrown by a task remains the original thrown VJ value.

## 3. Propagation rules

1. A task that returns normally resolves its `Task<T>` with the returned value.
2. A task that throws stores the thrown VJ value and its exception trace. A
   later `wait` rethrows that value, so an outer typed `catch` sees the same
   type as a synchronous call.
3. A task that returns an application error union, enum, struct, or nullable
   value does not become a task failure. The caller decides whether that value
   is an expected branch.
4. `state`, `isReady`, `isCancelled`, and `cancel` do not throw for ordinary
   state inspection. Invalid handles are the exception and produce
   `TaskError::InvalidHandle`.
5. `waitFor` throws `TimedOut` without changing the task state. The caller may
   poll, cancel if cancellation is still admissible, or wait again.
6. `cancel` succeeds only before task execution starts. A running task is not
   forcibly interrupted and returns `false` from cancellation.
7. `shutdown` rejects new work. Queued work removed by shutdown becomes
   `ProcessShutdown`; running work is allowed to finish according to the
   executor contract.

## 4. Multiple-task behavior

The first `std.task` surface does not add an implicit task group or aggregate
wait operation. A caller that loops over tasks observes failures in explicit
source order.

For the existing native `vj_future_all` combinator, the model is:

- all successful values are retained in input order;
- the first terminal failure wins the result state;
- cancellation wins over later resolution but does not cancel sibling futures;
- sibling futures continue under their own ownership and must be released;
- a future public aggregate API requires a separate design if the product needs
  all failure causes rather than one deterministic failure.

Parent cancellation never implicitly cancels child tasks. The caller must
retain and cancel each child or introduce a future task-group contract.

## 5. Diagnostics and source locations

Diagnostics must distinguish:

- the task operation (`wait`, `waitFor`, `cancel`, `spawnOn`, or `close`);
- task ID when one exists;
- task state at observation time;
- `TaskErrorKind` for runtime-generated failures;
- original VJ thrown type/value for user failures;
- source file/line/column only when compiler metadata actually exists;
- native cause and worker context for host failures.

The runtime must not label a native callback failure with the VJ source
location of its caller unless that location was explicitly captured and owned
by the task. Missing source metadata is reported as unknown.

The current VM-level mapping for the `TimedOut` observation is
`VJ_RESULT_TASK_TIMEOUT` (`TASK_TIMEOUT` in result-name diagnostics). This is
distinct from `VJ_RESULT_RUNTIME_ERROR` and does not change the underlying
future state. The eventual VJ `TaskError { kind: TimedOut }` value must retain
this mapping rather than reconstructing the kind from the diagnostic string.

## 6. Negative and race evidence

Current executable coverage in `tests/runtime/test_async.cpp` proves:

- repeated promise completion is rejected;
- cancellation cannot be overwritten by later resolution;
- bounded waits distinguish timeout from resolved, rejected, and cancelled
  terminal states without mutating a pending future;
- cancelled combinators stay cancelled;
- invalid post-shutdown task admission is rejected;
- releasing a pending future without waiting is safe;
- task and future ownership remains balanced;
- user task failure is preserved as a rejected future.

The focused command currently passes:

```text
zig build test-async
Results: 55/55 tests passed
```

Downstream implementation requirements, not blockers for this model contract:

- public VJ `std.task.waitFor` integration and its VJ-source diagnostic path;
- VJ-source diagnostics once `std.task` exists;
- source-location propagation from compiled VJ task closures;
- an explicit multi-task aggregate API, if a product reproduction proves it is
  needed.

The native timeout path is implemented as `vj_future_wait_for` and is covered
by timeout/non-terminal, completion-before-deadline, and cancellation-before-
deadline tests. These tests do not pretend to prove the not-yet-implemented
VJ `std.task` surface. The VJ-source diagnostic path is owned by
`VJLANG-LT-005` and `VJLANG-LT-006`, which must preserve the contract defined
here before exposing the public API.

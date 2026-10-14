# VJ Scheduling and Resource Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-29  
**Owner:** `VJLANG-LT-004`  
**Status:** Complete  
**Related contract:** [VJ Task Error and Outcome Contract](vj-language-task-error-contract-2026-07-29.md)

This document freezes the scheduling and resource rules for the first VJ task
runtime. It is intentionally explicit and small: VJ supports servers, games,
tools, desktop applications, and native products without hidden threads,
detached work, or a Web-specific scheduler model.

## 1. Executor configuration

`VjExecutorConfig` describes one bounded executor:

| Configuration | Contract |
|---|---|
| `SINGLE_THREADED` | Exactly one caller-driven worker. `num_threads` is normalized to `1`. `tick` is the frame-loop-friendly operation. |
| `THREAD_POOL` | A bounded shared queue and exactly `num_threads` worker threads. `num_threads == 0` is normalized to `1`. |
| `WORK_STEALING` | The current implementation has the same bounded shared-queue execution semantics as `THREAD_POOL`. The enum does not promise stealing until a separate contract and implementation exist. |
| `task_queue_size` | The maximum number of admitted task slots. `0` is normalized to `1`; a full queue rejects admission. |
| `enable_steal` | Reserved metadata for a future distinct work-stealing implementation. It does not change current behavior. |

Admission is atomic with shutdown. A task is either admitted and owns one
task-count slot, or it is rejected without retaining its argument or closure.
Nested work is explicit; there is no implicit child group or detached lifetime.

A task on a single-worker executor must not synchronously wait for a child
submitted to that same executor, because that deadlocks the only worker. Such
code must return, poll through explicit ticks, or use another executor. The
runtime does not claim arbitrary continuation preservation for
`vj_async_await`; the public VJ suspension contract is a later task-API gate.

## 2. Blocking behavior

Task callbacks execute on the worker that dequeues them:

1. Blocking I/O occupies that worker until the callback returns.
2. CPU-heavy work occupies that worker until the callback returns.
3. Host callbacks have the same behavior; the runtime does not silently create
   a second I/O pool or move callbacks elsewhere.
4. A blocking operation must use a deliberately sized executor or an explicit
   nonblocking host API. No hard real-time or latency guarantee is implied.
5. `vj_future_wait_for` is a bounded observation. A timeout does not cancel or
   detach the underlying callback.

## 3. Shutdown and join

Shutdown is a one-way idempotent transition:

1. `vj_executor_shutdown` closes admission.
2. Running callbacks are not forcibly interrupted.
3. Queued tasks are removed, their futures become cancelled with the
   process-shutdown meaning defined by the task error contract, and their task
   argument ownership is released exactly once.
4. Repeated shutdown calls have no additional effect.
5. `vj_executor_run` has one active caller per executor. A concurrent second
   call returns without taking ownership of the worker loop.
6. `vj_executor_destroy` requests shutdown and waits until an externally
   running `vj_executor_run` returns before releasing executor storage. The
   owner must not call destroy from one of its own task callbacks.

There is no silently detached task. After shutdown returns, no queued task can
start. A running task may still be finishing, and destruction waits for that
run path to leave the executor.

## 4. Resource ownership

Executor lifecycle and external resource lifecycle are separate:

| Resource | Required owner rule |
|---|---|
| Task argument or captured native value | Supply `VjAsyncTaskArgOwnership` when the task outlives the caller. Retain on admission and release on completion, failure, or queued cancellation. |
| Future value or error | Use `VjAsyncOwnership` hooks for aggregate or native-owned payloads. Future handles are explicitly retained/released. |
| Socket or file | The opener owns explicit close/defer behavior. Cancellation does not guess whether closing is safe. |
| Database connection | The pool or request scope owns checkout and return. GC timing is not connection cleanup. |
| Native handle / FFI object | The owning wrapper defines release. Unsupported callback or handle signatures fail closed. |
| Task-captured resource | Capture an owning reference or an explicitly stable borrow. Queued cancellation releases the task capture but does not invent cleanup for borrowed objects. |

`defer`, explicit close methods, pool scopes, and native ownership hooks remain
the cleanup mechanisms. GC keeps managed values live; it is not a shutdown
protocol and cannot replace external resource release.

## 5. Game-loop use

The frame thread remains explicit:

- Use a single-threaded executor with `tick` for small, known nonblocking work.
- Use a dedicated worker executor for blocking resource loads and publish the
  result through polling or future observation.
- Do not use an unbounded blocking wait from the frame thread. A bounded wait
  is still a frame stall for its duration and must be budgeted.
- Apply completed resource/state changes at a deterministic frame boundary;
  worker completion does not implicitly mutate game state.
- On exit, stop admission, cancel queued work, join the worker run path, then
  close external resources in their owning scopes.

## 6. Verification

```text
zig build test-async
Results: 61/61 tests passed
```

The lifecycle evidence covers normalized zero configuration, bounded
multi-worker overlap, single-worker nested submission without synchronous
child waiting, graceful shutdown of a running callback, queued cancellation,
post-shutdown admission rejection, repeated shutdown, task-argument release,
and server/game/compiler-tool-shaped workloads.

The contract does not claim actual work stealing, interruptible blocking
callbacks, or an implemented public VJ `std.task` API. Those require later
owner tasks.

# VJ concurrency foundation

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-29  
**Owner:** `VJLANG-FOUNDATION-011`

## Product decision

VJ does not add `async`/`await`, Promise, channel, or scheduler syntax to the
core language in this foundation wave. The language stays simple and gradual;
concurrency is a library/runtime capability with explicit ownership rather
than a second control-flow dialect.

The current baseline is:

| Need | Foundation contract |
|---|---|
| Tasks | Native host integrations use `VjAsyncTask` and `VjFuture`; ordinary VJ source remains synchronous until a public VJ concurrency module is separately designed. |
| Parallel execution | `VJ_EXECUTOR_THREAD_POOL` runs bounded worker threads; `VJ_EXECUTOR_WORK_STEALING` uses the same bounded parallel executor path until a distinct work-stealing contract is justified. |
| Waiting | `vj_future_get` and `vj_async_await` provide explicit future waiting; `std.time.sleep` remains the synchronous timer. |
| Cancellation | Future cancellation is one-shot and terminal; executor shutdown stops new work, cancels queued work, and releases its task arguments. |
| Synchronization | Runtime queues and atomics own cross-thread coordination. VJ code does not receive implicit shared mutable state or implicit thread safety. |
| Channels/message passing | Not part of the current VJ source surface. A channel enters only with a concrete product workload and ownership/close contract. |
| GC/native boundary | Native async ownership hooks retain and release aggregate values crossing futures/tasks; worker arguments must declare ownership. |
| Shutdown | Shutdown closes admission, cancels queued work, lets running callbacks finish, and destruction waits for an active run path; the owner must release futures and explicitly close external resources. GC timing is not a shutdown protocol. |

This is deliberately a finite baseline, not a claim that user-facing VJ
parallel functions already exist. Server, game, and tool code can use the
runtime through owning native integrations today; a VJ-level task API remains
an explicitly visible next product decision rather than accidental syntax.

## Root-cause fix and evidence

The executor previously exposed `num_threads` and thread-pool/work-stealing
types while `vj_executor_run` executed every task serially on the caller. The
runtime now executes configured multi-threaded runs through bounded worker
threads, and the regression test measures overlapping task execution rather
than only checking final values.

Verification:

```text
zig build test-async
Results: 61/61 tests passed
```

The suite covers futures, promises, cancellation, callbacks, task argument
ownership, aggregate/error transport, combinators, executor shutdown, and the
thread-pool overlap regression. It also rejects task admission after executor
shutdown and exercises a concurrent cancellation/resolve race, graceful
shutdown of a running callback, single-worker nested submission, and queued
resource cleanup. Its product
workload regression runs server
request handling, game frame updates, and a tool failure on the same executor,
then verifies deterministic result states and shutdown. The public VJ syntax decision remains explicit:
there is no current `async`/`await` or channel feature to teach as implemented.

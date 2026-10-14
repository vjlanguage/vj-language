# VJ Language Task Model Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-29
**Owner:** `VJLANG-LT-001`
**Status:** Complete for the model-definition scope
**Next owner:** `VJLANG-LT-002`

This document freezes the first task/concurrency model for VJ. It is a model
contract, not a claim that VJ source code already exposes these operations.
The current implementation is a native C ABI runtime used by host integrations.
The public VJ API is designed in the next task.

## 1. Product problem

The three target product classes need bounded asynchronous work:

| Product | Reproduction | Required behavior | Current evidence |
|---|---|---|---|
| Server | request handling can run independently of the caller | submit work, obtain a result, propagate failure, shut down deterministically | `tests/runtime/test_async.cpp`, `executor_product_workloads_have_deterministic_shutdown` |
| Game | resource loading must not become an implicit frame-loop thread | schedule work, observe completion, cancel/close explicitly, retain frame-owned values | same product workload test plus executor lifecycle tests |
| Compiler/tool | file or analysis jobs can run in parallel and report partial failure | bounded parallel execution, aggregate failure, stable exit behavior, deterministic shutdown | same product workload test plus `thread_pool_run_executes_tasks_concurrently` |

These are runtime-level reproductions today. They are not VJ source fixtures,
because the current language intentionally has no public task module or async
syntax. That missing source surface is the next design/implementation scope,
not evidence that unsupported syntax works.

## 2. Inventory of the current implementation

### 2.1 Future and promise

The public C ABI in `include/vj/async.hpp` provides:

- `VjFuture` states: `PENDING`, `RESOLVED`, `REJECTED`, and `CANCELLED`;
- one-shot `VjPromise` completion through resolve or reject;
- `vj_future_get`, `poll`, subscription, and unsubscription;
- one-shot terminal cancellation through `vj_future_cancel`;
- future combinators for mapping, recovery, all, and race operations;
- ownership hooks for values and errors crossing the async boundary.

The current contract is:

1. A future has one terminal state.
2. Resolve, reject, and cancel cannot overwrite an existing terminal state.
3. Cancellation is cooperative at the future/task boundary. It does not
   forcibly interrupt a callback that is already running.
4. A future result or error remains owned according to the ownership snapshot
   taken when the future is created.
5. A caller that obtains a future reference must release it.

### 2.2 Task

`VjAsyncTask` currently represents a host callback with:

- `CREATED`, `QUEUED`, `RUNNING`, `SUSPENDED`, `COMPLETED`, and `FAILED` states;
- an opaque argument and optional argument retain/release hooks;
- a result future;
- an executor association;
- an async context used by `vj_async_await`, `yield`, `return`, and `throw`.

The task callback is a native `VjAsyncTaskFn`. It is not currently produced by
the VJ compiler, and the saved frame structure is not a VJ-language continuation
contract. The future public API must not expose this implementation detail
without a separate compiler/VM design.

### 2.3 Executor

The runtime provides:

- single-threaded execution;
- bounded thread-pool execution;
- a work-stealing configuration surface;
- `spawn`, callback submission, `tick`, `run`, `shutdown`, and pending-count
  operations;
- explicit executor destruction and queued-task cleanup.

`vj_executor_run` uses one caller thread for single-threaded execution and the
configured worker count for multi-threaded execution. The overlap regression
must remain in place because exposing a worker-count field without concurrent
execution was a real previous defect. Executor configuration, nested work,
blocking behavior, shutdown, and resource ownership are frozen in the
[VJ Scheduling and Resource Contract](vj-language-scheduling-resource-contract-2026-07-29.md).

The current shutdown contract is deliberately narrow:

1. `vj_executor_shutdown` closes admission and sets the shutdown flag.
2. Running callbacks are not forcibly interrupted.
3. Queued tasks are cancelled and their argument ownership is released.
4. `vj_executor_destroy` waits for an active external run path before freeing
   executor storage.
5. The owner must release returned futures and explicitly close external
   resources.
6. GC timing is not a shutdown protocol for external resources.

### 2.4 Ownership and GC boundary

Values and errors crossing a future use `VjAsyncOwnership` hooks. Task arguments
may use `VjAsyncTaskArgOwnership`. The runtime treats payload bits as opaque and
must not guess whether a value is a GC aggregate, scalar, native handle, or
borrowed pointer. The owner of the VJ value decides retention and release.

The future VJ API must preserve this explicit boundary. It must not make every
task capture implicitly share mutable state or silently extend the lifetime of
external resources.

## 3. Chosen first public abstraction

The first user-facing VJ concurrency abstraction will be a standard-library
task module and explicit task handle. The first version will not add core
`async`, `await`, Promise-chain, channel, or actor syntax.

The model is:

```text
VJ code -> explicit task library API -> VJ runtime task boundary
        -> VM/native implementation -> future/result/error
```

The exact exported function and type names are owned by `VJLANG-LT-002`.
This document freezes the abstraction boundary only:

- task creation is explicit;
- synchronous execution remains the simplest path;
- waiting is explicit and observable;
- cancellation is explicit and cooperative;
- task results and failures are typed or explicitly dynamic at the existing
  VJ value boundary;
- executor ownership and shutdown are explicit;
- host callbacks remain a supported integration boundary;
- no implicit background thread is created by ordinary VJ code.

## 4. Models explicitly rejected for the first version

These models are not part of the first task API:

- Promise chaining as a second control-flow language;
- implicit threads for ordinary function calls;
- detached tasks with process-lifetime ownership;
- implicit shared mutable state or implicit thread safety;
- channels and actor mailboxes without a product-specific close/backpressure
  contract;
- forced interruption of arbitrary VJ code;
- compiler-visible async frames exposed directly as a public type;
- a Web-specific event-loop vocabulary.

They may only be reconsidered through a new finite task and the foundation
change gate with a concrete product reproduction.

## 5. Product reproduction evidence

The current runtime reproductions are executable through:

```bash
zig build test-async
```

The relevant tests are:

- `thread_pool_run_executes_tasks_concurrently`: proves configured worker
  overlap rather than serial execution;
- `executor_product_workloads_have_deterministic_shutdown`: covers server
  request handling, game frame update, tool failure, result states, and
  executor shutdown in one bounded workload;
- `async_cross_thread_payload_ownership` and
  `async_cross_thread_error_ownership`: prove explicit value/error ownership;
- `async_task_argument_ownership`: proves task argument lifecycle;
- `executor_shutdown`: proves the current shutdown path;
- `async_throw`, `future_cancel`, and the future cancellation-combinator tests:
  prove current terminal failure and cancellation behavior.

These tests prove the native runtime baseline only. A VJ-source product matrix
is intentionally deferred to `VJLANG-LT-002` through `VJLANG-LT-009`.

## 6. Subtask closure

- [x] **001.1** Current executor, future, cancellation, shutdown, worker, and
  ownership behavior inventoried from `include/vj/async.hpp`,
  `src/runtime/async.cpp`, and `tests/runtime/test_async.cpp`.
- [x] **001.2** Server, game, and compiler-tool runtime reproductions identified
  and mapped to executable test names; VJ-source reproductions explicitly marked
  blocked by the missing public VJ task surface.
- [x] **001.3** Library-first task abstraction selected; exact public API names
  deferred to `VJLANG-LT-002`.
- [x] **001.4** Promise-chain, implicit-thread, detached-task, channel, actor,
  forced-interruption, and Web-specific models rejected for the first version.
- [x] **001.5** This task-model contract published with lifecycle, ownership,
  waiting, failure, cancellation, shutdown, and product boundaries.
- [x] **001.6** Focused runtime evidence command and next owner recorded.

## 7. Exit and next step

`VJLANG-LT-001` is complete for task-model definition. It does not close the
public VJ task API, VM integration, native integration, or product parity.
The next allowed task is `VJLANG-LT-002`: design the public VJ task API.

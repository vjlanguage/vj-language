# VJ Public Task API Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-29
**Owner:** `VJLANG-LT-002`
**Status:** Complete for API-design scope
**Previous contract:** [VJ Language Task Model Contract](vj-language-task-model-contract-2026-07-29.md)
**Next owner:** `VJLANG-LT-003`

This document defines the smallest public VJ task API that can represent the
task model from `VJLANG-LT-001`. It is an API contract and design prototype;
it is not a claim that the `std.task` module is implemented in the current
runtime.

## 1. Design decisions

1. The public surface is a standard-library module, not core syntax.
2. `Task<T>` is a compiler/runtime-owned opaque generic handle. VJ code cannot
   construct one from an integer or inspect its native representation.
3. `Executor` is an explicit opaque owner for task scheduling. A convenience
   `spawn` path may use the process default executor, but custom executors must
   be explicitly created and shut down.
4. A task captures a typed zero-argument function value. Closure capture is the
   first argument mechanism; a separate untyped argument bag is not added.
5. Calling the function directly remains the synchronous alternative.
6. Waiting, polling, cancellation, timeout, closing, and executor shutdown are
   explicit operations.
7. Promise creation remains a host/runtime operation. VJ code receives task
   handles and results, not a second promise-construction language.
8. No implicit thread is created by an ordinary VJ function call.
9. The exact failure and error-aggregation type is owned by
   `VJLANG-LT-003`; this document freezes the operation shape and terminal
   states, not the final error taxonomy.

## 2. Public types

### 2.1 `Task<T>`

`Task<T>` represents one scheduled computation whose successful result has type
`T`. It is not user-constructible and is not an integer handle.

Required properties:

- copy/assignment creates another reference to the same task handle;
- dropping a reference does not cancel the computation;
- the runtime keeps the task alive while it is queued, running, suspended, or
  has an unread terminal result;
- `close` releases the caller's handle reference and is idempotent at the API
  boundary;
- a task result can be read repeatedly after completion while a live handle
  exists;
- captured VJ values are retained for the task lifetime and released after the
  task and all result references are closed.

### 2.2 `TaskState`

The public state view is a stable subset of the runtime state:

```vj
enum TaskState {
    Pending,
    Running,
    Ready,
    Failed,
    Cancelled,
    Closed
}
```

`Queued` and `Suspended` remain runtime diagnostics unless a product requires
them. The public API must not expose implementation-specific resumption frames.

### 2.3 `Executor`

`Executor` owns scheduling policy and its queued work. It is opaque and
explicitly closed:

```vj
struct ExecutorConfig {
    workerCount: int,
    queueLimit: int
}
```

The first public configuration intentionally omits work-stealing, affinity,
priority, and platform-specific thread attributes. Those are runtime policy,
not the initial language model.

## 3. Function API

The following signatures are the proposed first public surface. The names are
lowerCamelCase and follow the existing VJ standard-library naming convention.

### 3.1 Executor lifecycle

```vj
export func createExecutor(config: ExecutorConfig) -> Executor
export func defaultExecutor() -> Executor
export func shutdown(executor: Executor) -> bool
export func closeExecutor(executor: Executor) -> bool
```

Rules:

- `defaultExecutor()` returns a process-owned shared executor; callers do not
  close it directly.
- `createExecutor` returns an owned executor.
- `shutdown` rejects new work and cooperatively allows already-running work to
  finish; it does not forcibly interrupt VJ code.
- `closeExecutor` is valid only after shutdown and releases the caller's owner
  reference. It must diagnose or fail cleanly when work is still owned by the
  executor.
- repeated shutdown/close calls are deterministic and do not double-release.

### 3.2 Task creation and invocation

```vj
export func spawn<T>(work: fn() -> T) -> Task<T>
export func spawnOn<T>(executor: Executor, work: fn() -> T) -> Task<T>
```

Examples:

```vj
func loadAsset() -> string {
    return readAssetFromDisk()
}

let assetTask: Task<string> = task.spawn(loadAsset)
let customTask: Task<int> = task.spawnOn(executor, () => compileBatch(files))

// The synchronous alternative remains ordinary VJ.
let assetNow: string = loadAsset()
```

Rules:

- `spawn` uses the process default executor.
- `spawnOn` requires an owned or process-owned executor handle.
- Closure capture is explicit in the source expression; captured values are
  retained by the runtime according to the existing GC/native boundary.
- A task starts at most once.
- A task function cannot access an implicit mutable global task context.
- A task function may call ordinary synchronous VJ code.
- A task function returning `T` resolves the task; a task failure enters the
  error state owned by `VJLANG-LT-003`.

### 3.3 State, waiting, and results

```vj
export func state<T>(task: Task<T>) -> TaskState
export func isReady<T>(task: Task<T>) -> bool
export func wait<T>(task: Task<T>) -> T
export func waitFor<T>(task: Task<T>, timeoutMs: int) -> T
export func close<T>(task: Task<T>) -> bool
```

Rules:

- `state` and `isReady` do not block.
- `wait` blocks or yields according to the owning execution environment and
  returns the successful `T` value.
- `waitFor` has the same result contract but throws a `TaskError` with kind
  `TimedOut` when the deadline expires. Timeout is an observation of the wait
  operation; it does not silently cancel the underlying task.
- `wait` and `waitFor` may be called repeatedly after success while the task
  handle remains open.
- Waiting on a closed handle is an error, never an implicit resurrection.
- `close` releases the caller's handle. It does not cancel running work.
- Reading a failed or cancelled task follows the explicit error
  contract from `VJLANG-LT-003`; it never returns a fabricated default `T`.

### 3.4 Cancellation

```vj
export func cancel<T>(task: Task<T>) -> bool
export func isCancelled<T>(task: Task<T>) -> bool
```

Rules:

- cancellation is cooperative and terminal at the task boundary;
- queued work may be prevented from starting;
- running VJ code is not forcibly interrupted; `cancel` returns `false` when
  the task is already running, so the caller cannot mistake a cancellation
  request for completed cancellation;
- a task that has already completed cannot be cancelled;
- repeated cancellation is deterministic and returns `false` after the first
  terminal transition;
- task cancellation does not silently cancel unrelated captured tasks;
- external resources still require explicit cleanup through `defer` or their
  owning library API.

### 3.5 Independent cancellation sources

```vj
export func createCancellationToken() -> any
export func createCancellationTokenAfter(delayMs: int) -> any
export func isCancellationToken(value: any) -> bool
export func cancelToken(value: any) -> bool
export func isTokenCancelled(value: any) -> bool
export func closeCancellationToken(value: any) -> bool
```

An independent cancellation token is separate from a task handle. It exists
for an owner API such as an HTTP request to consume without changing the
cooperative `std.task.cancel` state machine:

- `createCancellationToken` creates one owner-scoped cancellation source;
- `createCancellationTokenAfter` requires a non-negative integer and creates a
  one-shot owner-loop cancellation source; its timer is cancelled when the
  source is explicitly cancelled, closed, or reclaimed;
- the first `cancelToken` call wins and returns `true`; repeated cancellation
  returns `false` and does not resurrect or rewrite a completed operation;
- `isCancellationToken` is a side-effect-free type/liveness predicate;
  operations that require a token reject other values and closed tokens;
- `closeCancellationToken` releases the source and invalidates it; dropping a
  local value is not an implicit cancellation request;
- an HTTP owner checks the source before transport admission and at its own
  event-loop cancellation checkpoints. It must publish a structured
  `cancelled` result and close its owned transport state; it must not forcibly
  interrupt running VJ code or mutate the generic task cancellation contract.

The public B05 slice proves pre-admission and owner-loop in-flight GET, POST,
custom-method, and status cancellation, including structured `Result::Err`
mapping in VM/native process modes. Body-limit and redirect policy remain
separate HTTP owner tasks.

## 4. API deliberately excluded from the first version

The first public API does not include:

- `async` or `await` keywords;
- Promise chaining or user-created Promise objects;
- detached/fire-and-forget task creation;
- implicit task groups or implicit cancellation scopes;
- channels, actor mailboxes, or shared mutable task state;
- forced thread interruption;
- generic argument bags such as `any[]` for task invocation;
- work-stealing and thread-affinity controls in VJ source;
- task completion callbacks that outlive the task handle without an explicit
  subscription owner.

Each excluded item needs a new product reproduction and a separate owner task.

## 5. Product examples

The design prototype is stored in
`docs/plan/vjTaskApiPrototype.vj`. It contains three non-executable design
examples using only current VJ call, closure, generic, and error syntax:

- server request work with timeout and explicit shutdown;
- game resource loading with frame-owned state and cancellation;
- compiler-tool batch work with an explicit executor and repeated result read.

The file is intentionally outside `examples/` and is marked design-only until
the `std.task` module exists. It must not be presented as a runnable example.

## 6. Subtask closure

- [x] **002.1** Creation and invocation are specified through `spawn`,
  `spawnOn`, typed zero-argument function values, closure capture, and direct
  synchronous invocation as the alternative.
- [x] **002.2** Waiting and result access are specified through `state`,
  `isReady`, `wait`, `waitFor`, repeated reads, and explicit closed-handle
  behavior.
- [x] **002.3** Cooperative cancellation and timeout ownership are specified;
  forced interruption is rejected and final error taxonomy is delegated to
  `VJLANG-LT-003`.
- [x] **002.4** Task and executor ownership, GC reachability, copying,
  dropping, closing, and shutdown behavior are specified.
- [x] **002.5** Invalid waits, closed executors, repeated cancellation, closed
  handles, timeout, and non-fabricated failure results have explicit diagnostic
  requirements.
- [x] **002.6** The smallest API is prototyped in
  `docs/plan/vjTaskApiPrototype.vj` without adding core syntax or claiming
  current runtime support.

## 7. Acceptance and next step

`VJLANG-LT-002` is complete for API-design scope. The next required task is
`VJLANG-LT-003`, which must freeze task outcome and error propagation semantics
before `std.task` implementation begins.

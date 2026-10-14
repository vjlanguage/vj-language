# VJ Task API

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

`std.task` is VJ's small, explicit task API for product code that needs
owner-controlled deferred work. The library works with opaque task handles and
ordinary VJ functions or closures.

Accepted language syntax `async` / `await`
(`VJLANG-PROP-2026-07-31-async-await`) has a **mandatory Node.js-like product
target**: public **Promise**, **nextTick / microtask / macrotask** queues, and
`async`/`await` on that model (contract §0.2 / §8–§9). Language `async`/
`await` lower onto `std.promise` (`fromAsyncBody` / `awaitValue`); resume is
microtask-scheduled. `std.task` remains the explicit-handle
ownership/cancel/close and libuv probe API — not the semantic identity of
`async`/`await`. Any native host fiber used for C-stack park is a private
implementation detail, not the product async model.

## Scope

The first task model is deliberately narrow:

- a task is admitted to the current VM/native owner queue;
- the owner executes the callable when it pumps that queue;
- a task result or original thrown value remains observable while its handle is
  live;
- cancellation, timeout observation, and explicit close are separate actions;
- `std.task` does not invent promise chaining, implicit threads, channels, or
  actor syntax (those need separate proposals).

The API does not promise background execution of a VJ callable on an arbitrary
worker. `timer` and `poolResult` use the libuv submodule for delay and
threadpool admission; worker threads never execute VJ callables.

## Import

```vj
import task from "std.task"
```

## Public functions

| Function | Signature | Meaning |
|---|---|---|
| `spawn` | `spawn(work: any) -> any` | Admit a callable and return an opaque task handle. |
| `timer` | `timer(delayMs: int) -> any` | One-shot libuv timer; resolves to `1`. |
| `poolResult` | `poolResult(result: int) -> any` | Libuv threadpool job; resolves to `result` (no VJ on workers). |
| `tcpLoopback` | `tcpLoopback() -> any` | Libuv TCP 127.0.0.1 connect probe; resolves to `1`. |
| `udpLoopback` | `udpLoopback() -> any` | Libuv UDP 127.0.0.1 send/recv probe; resolves to `1`. |
| `isTask` | `isTask(value: any) -> bool` | Test whether a value is a live task handle. |
| `state` | `state(value: any) -> string` | Read `pending`, `running`, `ready`, `failed`, `cancelled`, or `invalid`. |
| `isReady` | `isReady(value: any) -> bool` | Check whether the task reached a terminal state. |
| `waitFor` | `waitFor(value: any, timeoutMs: int) -> any` | Pump owner work when permitted and observe the result. |
| `cancel` | `cancel(value: any) -> bool` | Attempt the single-winner cancellation transition. |
| `isCancelled` | `isCancelled(value: any) -> bool` | Check for the terminal `cancelled` state. |
| `createCancellationToken` | `createCancellationToken() -> any` | Create an independent owner-scoped cancellation source. |
| `createCancellationTokenAfter` | `createCancellationTokenAfter(delayMs: int) -> any` | Create a source cancelled by the owner loop after a non-negative delay. |
| `isCancellationToken` | `isCancellationToken(value: any) -> bool` | Test whether a live value is a cancellation token. |
| `cancelToken` | `cancelToken(value: any) -> bool` | Cancel the source; only the first call wins. |
| `isTokenCancelled` | `isTokenCancelled(value: any) -> bool` | Observe the source's cancellation state. |
| `closeCancellationToken` | `closeCancellationToken(value: any) -> bool` | Release and invalidate the source. |
| `close` | `close(value: any) -> bool` | Release the task transport and invalidate the handle. |
| `pump` | `pump(maxTasks: int) -> int` | Execute up to `maxTasks` queued owner tasks; `0` drains all queued work. |
| `isOwnerThread` | `isOwnerThread() -> bool` | Check whether the caller is the owner thread. |

`spawn` rejects non-callables. It does not expose a `VjFuture*`, raw pointer,
or integer resource handle to VJ code.

## Lifecycle

```text
spawn -> pending -> running -> ready
                       |        |
                       v        v
                    failed   close -> invalid

pending -> cancelled -> invalid after close
pending -> timeout observation (still pending)
```

`running` is reached when owner execution starts. Cancellation can win only
before execution starts. A completed or running task cannot be cancelled by a
later call.

## Waiting and timeout

`waitFor` is owner-safe and bounded. A zero timeout is a nonblocking
observation. A positive timeout may pump owner work while the caller is the
owner; observing a timeout does not cancel the task or change `pending` to a
terminal state.

The current ABI uses `0` as the non-result timeout/invalid observation value.
Callers that need to distinguish a legitimate zero result must inspect
`state`, `isReady`, or `isCancelled` rather than treating the return value
alone as a completion proof.

Successful results are repeatable while the handle remains live. A failed task
rethrows the original VJ thrown value on each observation; it is not replaced
with a generic promise error.

```vj
func loadLevel() -> int {
    return 7
}

func main() -> int {
    let handle: any = task.spawn(loadLevel)
    assert(task.state(handle) == "pending")

    let result: any = task.waitFor(handle, 100)
    assert(result == 7)
    assert(task.state(handle) == "ready")
    assert(task.waitFor(handle, 0) == 7)

    assert(task.close(handle))
    assert(!task.isTask(handle))
    return 0
}

main()
```

## Failure and cancellation

```vj
func failWork() -> int {
    throw "compile failed"
}

func main() -> int {
    let failed: any = task.spawn(failWork)
    mut observed = false
    try {
        let ignored: any = task.waitFor(failed, 100)
    } catch (error) {
        assert(error == "compile failed")
        observed = true
    }
    assert(observed && task.state(failed) == "failed")

    let cancelled: any = task.spawn(failWork)
    assert(task.cancel(cancelled))
    assert(task.isCancelled(cancelled))
    assert(task.pump(1) == 1)
    assert(task.state(cancelled) == "cancelled")

    task.close(failed)
    task.close(cancelled)
    return 0
}

main()
```

Cancellation prevents a pending callable from running. It does not rewrite a
task that has already started or completed.

## Independent cancellation sources

Cancellation tokens are explicit owner resources, not task handles. They are
intended for APIs such as HTTP to consume while preserving the existing rule
that `std.task.cancel` cannot forcibly interrupt running VJ code. The first
`cancelToken` call returns `true`; repeated calls return `false`. Closing a
token invalidates it and does not silently cancel unrelated work.

`createCancellationTokenAfter(delayMs)` requires a non-negative integer and
arms a one-shot timer on the current owner loop. When the timer fires it is
equivalent to the first `cancelToken` transition; explicit cancellation and
closing the token cancel the timer and release its retained future. A negative
delay is rejected before a token is created.

An HTTP owner checks a token before transport admission and at its own
event-loop cancellation checkpoints. The current public migration slice proves
pre-admission and owner-loop in-flight GET, POST, custom-method, and status
cancellation with structured `Result::Err` and `code="cancelled"` in VM/native
process modes on macOS and Linux.

## Ownership and shutdown

Task handles are opaque managed values on the VM path and opaque registry
tokens on the native path. Captured closures, arguments, results, and original
error values remain owned until the task transport and its future are released.

Call `close` when a handle is no longer needed, including after success,
failure, cancellation, or abandonment. `close` is idempotent at the public
boundary: the first close returns `true`; a later close returns `false`, and
operations on the closed handle are invalid.

For graceful product shutdown:

1. stop admitting new work;
2. cancel pending work that should not run;
3. wait or otherwise observe work that must finish;
4. close every task handle;
5. close external resources such as files and database connections.

Do not rely on dropping a local variable as an implicit cancellation request.

## Product usage boundary

The server, game, and compiler-tool fixtures in
`tests/misc/testServerProductFixture.vj`,
`tests/misc/testGameProductFixture.vj`, and
`tests/misc/testToolProductFixture.vj` are the executable reference for the
current lifecycle. Their combined gate is
`scripts/checks/language/check_vj_product_fixtures_vm_native.sh`.

Channels, actors, and implicit worker scheduling of VJ frames remain outside
this reference. Language `async`/`await` is documented in the language
reference and the async/await contract; it reuses the functions above.

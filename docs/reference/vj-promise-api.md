# VJ Promise API

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

`std.promise` is VJ's Node-aligned language Promise. It is distinct from the
low-level `async.h` future write-side used by `std.task` handles.

**Authority:** `docs/plan/vj-language-async-await-contract-2026-07-31.md` §0.2 /
§8–§9. Language `async` / `await` lower onto this module
(`fromAsyncBody` / `awaitValue`). Reactions run as **microtasks**; timers and
IO advance as libuv **macrotasks** after queue checkpoints.

**Claim wall:** do not claim full Node.js mechanism parity from keyword
presence alone. Use `make check-vj-async-await-nodejs-mechanism` as the gate.
A private native host fiber (if present) is not the product async model.

## Import

```vj
import promise from "std.promise"
```

## Construction and settle

| API | Node analogue | Notes |
|---|---|---|
| `create(executor)` | `new Promise(executor)` | Executor runs synchronously; first settle wins |
| `resolve(value)` | `Promise.resolve` | Identity for Promise values |
| `reject(reason)` | `Promise.reject` | |
| `fulfill(p, value)` / `rejectWith(p, reason)` | (host helpers) | Settle a pending handle; not Node statics |

## Reactions

| API | Node analogue | Notes |
|---|---|---|
| `then(p, onFulfilled, onRejected)` | `then` | Pass `null` for a missing handler; runs as microtask |
| `catchError(p, onRejected)` | `catch` | Named `catchError` because `catch` is a keyword |
| `finallyDo(p, onFinally)` | `finally` | Named `finallyDo` because `finally` is a keyword |

## Statics

| API | Node analogue |
|---|---|
| `all(items)` | `Promise.all` |
| `race(items)` | `Promise.race` |
| `allSettled(items)` | `Promise.allSettled` → `PromiseSettledResult` rows |
| `any(items)` | `Promise.any` (all-reject → `AggregateError`) |

## Introspection

| API | Meaning |
|---|---|
| `isPromise(value)` | Live language Promise handle |
| `state(p)` | `"pending"` / `"fulfilled"` / `"rejected"` / `"invalid"` |
| `result(p)` | Settled value or reason (`null` while pending) |

## Language bridges (not Node public surface)

| API | Role |
|---|---|
| `fromAsyncBody(work)` | Desugar target for `async f()` — returns a Promise |
| `awaitValue(value)` | Desugar target for `await e` — Promise / task / plain |
| `waitSettled(p)` | Owner stay-alive for `async main` (throws on reject) |

## Ordering

1. Synchronous executor / sync start of `async` body until first `await` park.  
2. `nextTick`-equivalent and microtask / Promise jobs.  
3. libuv macrotasks (`setTimeout`, `setImmediate`, task timers/IO).  

Owner drain after the top-level turn is `eventLoop.drainUntilIdle` (VM host and
native `main`). Unhandled rejections fail closed unless
`process.onUnhandledRejection` is installed — see the async/await contract H2.

## Related

- Language syntax: [language-reference.md](language-reference.md) (`async` / `await`)
- Explicit task handles: [vj-task-api.md](vj-task-api.md)
- Event-loop queues: `std.eventLoop`

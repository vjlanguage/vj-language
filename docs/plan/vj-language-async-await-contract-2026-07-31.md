# VJ Language `async` / `await` Contract

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-31  
**Owner proposal:** `VJLANG-PROP-2026-07-31-async-await` (accepted)  
**Process:** `VJLANG-LT-042` / foundation change gate `VJLANG-FOUNDATION-016`  
**Library track:** Async / event / IO → **libuv**  
(`docs/plan/vj-language-star-max-library-selection-2026-07-30.md`)

## 0. Hard rule (owner — non-negotiable)

**VJ `async` / `await` usage must match Node.js.**

This is the product acceptance bar. Not “inspired by”, not “sugar over
`waitFor`”, not “good enough for demos”. **Usage parity with Node.js is
mandatory.**

### 0.1 Usage vs mechanism (owner clarification — mandatory claim wall)

**Matching surface syntax / mid-await parking is not the same as matching Node.js mechanisms.**

Owner clarification (2026-07-31): shipping keywords, `async main` shape,
sequential `await`, `for`/`try`/`catch`, VM frame park, or native fiber park
**does not** mean VJ has Node.js `async`/`await` mechanism parity. Those are
necessary progress toward §0 usage; they are **not** closure of the mechanism
bar.

| Layer | Required for §0 | Shipped today? |
|---|---|---|
| Usage shape (write/read like Node) | Yes | Largely yes (fixtures green) |
| Mid-await suspend (return to loop, not nested sleep) | Yes | Yes (VM park; native private fiber host) |
| Node-like **mechanism** (awaitable model + event-loop resume ordering) | Yes — contract not closed without it | **Shipped** — G1 green; §7 Closed (2026-07-31) |

**Mechanism gaps that must remain documented until fixed:**

| Node.js mechanism | VJ today (not accepted as end state) |
|---|---|
| `async` returns a **Promise** | **P4 shipped** — `fromAsyncBody` |
| Public **Promise** API (`then` / `catch` / `finally` / `resolve` / `reject` / `all` / …) | **P1–P3 shipped** via `std.promise` |
| `await` = PromiseResolve + reaction on **microtask** queue | **A1–A3 / S1 shipped** — `awaitValue` + microtask resume |
| **nextTick** queue + **microtask** queue + **macrotask** (libuv phases) | nextTick + microtask + macrotask drain shipped (Q1–Q5) |
| Stackless async continuation (V8) | **Product model:** Promise/microtask (VM stackless park). Native host may still use a **private** fiber for C-stack park; not the documented model (S2). |
| `await` of non-thenable → `Promise.resolve` | **A2 shipped** |

### 0.2 Owner requirement (2026-07-31): Promise + queues must match Node.js

**A Promise design is required, and the microtask / macrotask mechanisms (including Node's `nextTick` queue) must all match Node.js.**

This supersedes earlier “no Promise type name” wording in this contract and
the proposal’s “out of scope: Web Promise type identity” for the **Node
Promise model**. VJ must ship:

1. A public **`Promise`** type/API aligned with Node.js Promise semantics
   (not a second invented thenable dialect).
2. A **microtask / Promise-jobs** queue that drains like Node/V8.
3. A **macrotask** path driven by **libuv** phases (timers, poll/IO, check /
   immediate, close) with Node-observable ordering vs microtasks.
4. A **nextTick-equivalent** queue with Node priority vs Promise microtasks
   (see §9).
5. `async`/`await` lowered onto **Promise + those queues**, not onto
   spawn/waitFor as the semantic end state.

Out of scope unless separately proposed: browser DOM APIs, `MutationObserver`,
full `process` object surface beyond the queue/lifetime bits needed for
Promise/async.

### Forbidden as the end state

- Treating `await` as blocking `task.waitFor` on the caller thread.
- Treating mid-await park on top of spawn/waitFor desugar as “Node-compatible
  mechanism done”.
- Omitting public `Promise` or faking queues only for demos.
- Inventing a non-Node thenable dialect instead of Node Promise semantics.
- Routing async/await / Promise ownership through CAF or raylib.
- Documenting spawn/wait sugar, fiber park alone, or checker-green fixtures as
  “done / Node mechanism aligned”.

Concrete usage meaning:

| Node.js usage | VJ must match |
|---|---|
| Write `async function f() { ... }` | Write `async func f() { ... }` / `async fn` |
| Call `f()` and get an awaitable immediately | Call returns awaitable; body is not forced sync on the caller |
| Inside async: `const x = await something()` | Inside async: `let x = await something()` — same shape |
| Chain dependent steps with sequential `await` | Same sequential reading order |
| Use `await` inside `if` / `for` / `while` / `try`/`catch` | Same — ordinary control flow, not a second dialect |
| `await` only inside `async` | Same — outside `async` is an error |
| Completion via the event loop (libuv in Node) | Completion via **libuv** track in VJ |
| Sync `main`/top-level does not freely `await` without an async boundary | Same rule until/unless a separate top-level await proposal exists |

### Three-library map (do not confuse)

| Library | Owns | Relationship to `async`/`await` |
|---|---|---|
| **libuv** | Event loop, timers, non-blocking IO | **Required** under Node-like `async`/`await` |
| **CAF** | Actor / mailbox | Separate track |
| **raylib** | Game host | Separate track |

## 1. Surface

- `async` may precede `func` / `fn` (including after `export` / visibility).
- `await` is a prefix expression: `await <expr>`.
- Public **`Promise`** type and Node-aligned Promise API (see §9).
- Queue APIs needed for Node parity: microtask scheduling, nextTick-equivalent,
  timer/immediate macrotasks (names may live under `std` / `std.process` —
  exact module path is an implementation choice, semantics are not).
- No `async` arrow sugar wave, no `channel` / `actor` keywords in this contract.

## 2. Target semantics (Node usage + Promise + queues)

**Required end state:**

- `async` body is a suspendable activation (Node-like).
- Calling `async f()` returns a **`Promise`** immediately (Node).
- `await e` performs Node-like PromiseResolve(`e`), suspends, and resumes via
  the **microtask / Promise-jobs** queue.
- Failures from awaited work propagate like Node rejected-await into the
  surrounding `try`/`catch` when present.
- VJ frames do not execute on arbitrary worker threads.
- **Queues:** nextTick-equivalent → microtasks → libuv macrotask phases, with
  Node-observable ordering (see §9).
- **Mechanism:** spawn/waitFor desugar is not the semantic end state.

**Canonical usage shape (must work):**

```vj
async func stepA() -> int {
    return 1
}

async func stepB(n: int) -> int {
    return n + 1
}

async func pipeline() -> int {
    let a = await stepA()
    let b = await stepB(a as int)
    return b as int
}
```

A Node developer reading this must recognize the same usage pattern as Node
`async`/`await` (declaration, sequential await, ordinary control flow).

**Shipped mechanism (accepted 2026-07-31 — see §7 Closed):**

- Product awaitable = Promise; resume via microtask / event-loop drain.
- `await` is not `task.waitFor`; spawn/waitFor remains orthogonal (`std.task`).
- Native may use a private fiber for stackful await; that is not the product model
  (S2 claim wall).

## 3. Semantics rules

- `await` only inside `async`.
- Non-awaitables are Promise-resolved (Node `await 1` behavior), not silently
  rejected, unless a later owner amendment says otherwise.
- Claim wall: **usage + Promise + micro/macro/nextTick queues must match
  Node.js**; closed when §7 is Closed and G1 is green.

## 4. Verification

**Interim (keywords / park — not full Node mechanism parity):**

```text
make check-vj-async-await
make check-vj-async-await-nodejs-semantics
```

**Target (required for contract closure — usage + mechanism):**

```text
make check-vj-async-await-nodejs-semantics
```

Must prove:

1. Usage shape in §2 works without caller-side `waitFor` ceremony inside the
   async pipeline.
2. `await` of a libuv-backed awaitable (e.g. timer) suspends/resumes via the
   loop — not disguised blocking wait.
3. `await` in `for` and `try`/`catch` with Node-like ordering and failure
   propagation.
4. VM + native parity.
5. Docs state §0 and §0.1 as the hard rule / claim wall.
6. **Mechanism:** language `await` is Promise + microtask resume, not
   `waitFor`; public Promise API and Node queue ordering fixtures are green
   (see §8–§9). Until then the contract stays open even if items 1–5 are green.

## 5. Fixtures

- Negative: `tests/misc/testAsyncAwaitOutsideAsync.vj`
- Product positive (Node entry shape): `tests/misc/testAsyncAwaitServerPipeline.vj`
- Library pressure: `tests/misc/testAsyncAwaitLibraryPressure.vj`
- Node + libuv target: `tests/misc/testAsyncAwaitNodejsSemantics.vj`
- Control flow (`for` + `try`/`catch` await): `tests/misc/testAsyncAwaitControlFlow.vj`

## 6. Progress (2026-07-31 loop)

Shipped toward §0 **usage / park** (not mechanism closure):

- [x] Node usage shape: `async main`, sequential `await`, no sync `waitFor`
  ceremony inside the async pipeline
- [x] `await task.timer(...)` (libuv) VM + native via
  `make check-vj-async-await-nodejs-semantics`
- [x] `vj_async_await` returns to the executor mid-await (no cooperative wait loop)
- [x] VM-frame park/resume for language `await` inside task bodies
  (`vj_vm_request_await_suspend` → park activation → libuv/future resume;
  resume preserves owner IP/module so outer `waitFor` continues correctly)
- [x] Native-codegen stackful fiber park for language `await` inside task
  bodies (`mmap` fiber stack + `setjmp`/`longjmp` host switch; unbounded
  `waitFor(-1)` from an active fiber parks and returns to the owner pump /
  libuv loop; outer sync `waitFor` still cooperatively pumps)
- [x] `await` in `for` and `try`/`catch` with failure propagation
  (`tests/misc/testAsyncAwaitControlFlow.vj` VM + native; native fiber
  exception path must not clear/cleanup while still on the fiber stack)
- [x] **Mechanism parity (§0.2 / §8–§9):** Promise + nextTick/micro/macro
  queues + async/await on that model — gated by
  `make check-vj-async-await-nodejs-mechanism` (G1).

## 7. Closure rule

**Closed (2026-07-31).** §0 usage, mid-await park, and §8 mechanism items are
evidenced with VM + native checkers. Authoritative mechanism gate:
`make check-vj-async-await-nodejs-mechanism` (includes usage/nodejs-semantics
regression). Private native host fiber (if any) is not the product model.

Outer sync owner `waitFor` (async-main stay-alive) may still cooperatively
pump as a host boundary; that must not be confused with nested disguised
blocking inside an async activation, and must not be cited as mechanism
parity.

Owner one-liner: **async/await usage must match Node.js.**
Owner claim wall: **Surface usage/parking is not mechanism parity; Promise plus micro/macro/nextTick queues are required; spawn/waitFor is not the end state.**

## 8. Node.js mechanism TODO (authoritative execution queue)

Map of **Node.js / V8 / libuv** → **required VJ work**. Execute in §8.10
order. Do not mark the contract closed while any item is unchecked.

Reference model (Node):

1. `async function` creates and returns a **Promise** immediately.
2. `await x` → PromiseResolve(`x`) + reaction; continuation is a **Promise job
   (microtask)**.
3. After a turn / between macrotasks: drain **nextTick** then **microtasks**,
   then advance **libuv macrotask phases** (timers → pending → poll → check →
   close). Microtasks also drain between phase callbacks (Node rule).
4. Async functions are **stackless** state machines.
5. Public Promise API matches Node usage (then/catch/finally/statics).

### 8.1 Promise type and API (Node: `Promise`)

- [x] **P1 — Public `Promise` type** (Phase 2 partial — 2026-07-31)
  - States: pending / fulfilled / rejected (Node).
  - Constructor: `std.promise.create((resolve, reject) => { ... })` with Node
    executor timing (executor runs sync; resolve/reject settle at most once).
  - Runtime: `vj_js_promise_*` (distinct from async.h future write-side).
  - Evidence: `./scripts/checks/language/concurrency/check_vj_promise_p1.sh` /
    `make check-vj-promise-p1` — F-P1-01/02 VM + native.
  - **P2** still owns `then`/`catch`/`finally` + microtask reactions + thenables.

- [x] **P2 — Instance API** (Phase 2 — 2026-07-31)
  - `std.promise.then` / `catchError` / `finallyDo` with microtask reactions
    (`catch`/`finally` are language keywords).
  - Thenable assimilation for Promise handles via `resolve` adopt.
  - Evidence: `./scripts/checks/language/concurrency/check_vj_promise_p2.sh` / `make check-vj-promise-p2`
    — F-P2-01/02/03 VM + native (then before timer(0)).

- [x] **P3 — Static API (Node core set for v1)** (Phase 2 — 2026-07-31)
  - `std.promise.resolve` / `reject` / `all` / `race` / `allSettled` / `any`.
  - Promise values are tagged `VJ_OBJ_JS_PROMISE` objects (not bare ints) so
    `resolve(1)` cannot collide with registry handle id 1.
  - Settle helpers renamed to `fulfill` / `rejectWith`.
  - Evidence: `./scripts/checks/language/concurrency/check_vj_promise_p3.sh` / `make check-vj-promise-p3`
    — F-P3-01..05 VM + native (keeps P2 green).
  - Deferred unless needed for §0 demos: `Promise.withResolvers`,
    `Promise.try` (add when Node-compat pressure appears).

- [x] **P4 — `async` returns `Promise`** (Phase 5 — 2026-07-31)
  - Calling `async f()` returns a Promise of the body result/rejection via
    `promise.fromAsyncBody` (not user-facing `task.spawn` identity).
  - Sync-start until first await; reject reason is the original thrown value.
  - Evidence: `./scripts/checks/language/concurrency/check_vj_promise_p4.sh` / `make check-vj-promise-p4`
    — F-P4-01..03 VM + native (keeps P3 green). Nested `await asyncFn()`
    is owned by A1/S1 (Promise await + microtask resume; not `task.waitFor`).

### 8.2 Queues: nextTick + microtask + macrotask (Node event loop)

- [x] **Q1 — Microtask / Promise-jobs queue** (Phase 1 — 2026-07-31)
  - Holds Promise reactions, `queueMicrotask`-equivalent, `await` continuations.
  - Drain exhaustively before next macrotask / phase advance (Node/V8).
  - Shipped: `vj_microtask_enqueue` / `vj_event_loop_drain_microtasks` /
    `vj_event_loop_drain_once` skeleton; `std.eventLoop.queueMicrotask`;
    VM host drain after `vj_vm_run`; native drain on generated `main` return.
  - Evidence (interim, pre-Promise): `./scripts/checks/language/concurrency/check_vj_event_loop_microtask.sh`
    — F-Q1-01/02 FIFO + nested drain, VM + native.
  - Full Node evidence (`Promise.resolve().then` before `timer(0)`) lands with
    P1–P3 + Q3; do not treat Q1 alone as mechanism closure.
  - **Q5** owner-loop drain is shipped with Q3 macrotask evidence (see Q5).

- [x] **Q2 — nextTick-equivalent queue** (Phase 3 — 2026-07-31)
  - Node: `process.nextTick` drains **before** Promise microtasks after a
    normal callback/stack (CJS-style host default for VJ scripts unless a
    later ESM-eval rule is proposed).
  - API: `std.eventLoop.nextTick`; runtime `vj_next_tick_enqueue`.
  - Drain: nextTick checkpoint → microtask checkpoint → repeat while either
    queue gained work (matches Node oracle for nextTick-from-microtask).
  - Evidence: `./scripts/checks/language/concurrency/check_vj_event_loop_nexttick.sh` /
    `make check-vj-event-loop-nexttick` — F-Q2-01/02 + matrix VM + native.
  - Recursive nextTick starvation of timers remains intentional (documented;
    do not “fix”; full timer evidence waits on Q3).

- [x] **Q3 — Macrotask / libuv phases** (Phase 4 — 2026-07-31)
  - Align with Node libuv phases used by product code:
    - **timers** — `std.eventLoop.setTimeout` → libuv timer
    - **poll / IO** — libuv IO completions (existing `task` probes; F-Q3-04 deferred)
    - **check** — `std.eventLoop.setImmediate` → libuv check (+ idle keep-alive)
    - **close** — close callbacks when IO handles close
  - Between phase callbacks: drain nextTick then microtasks (Node) from the
    macrotask trampoline and again in `drainUntilIdle` after `UV_RUN_ONCE`.
  - Evidence: `./scripts/checks/language/concurrency/check_vj_event_loop_macrotask.sh` /
    `make check-vj-event-loop-macrotask` — F-Q3-01/02/03 + F-Q5-02, VM + native.

- [x] **Q4 — `queueMicrotask`-equivalent** (Phase 3 — 2026-07-31)
  - Schedules into the Promise microtask queue without creating a Promise
    (`std.eventLoop.queueMicrotask` / `_queue_microtask`).
  - Evidence: F-Q4-01 FIFO with `Promise.then`; F-Q2-Q4-01 matrix vs
    nextTick — same checker as Q2 (VM + native).

- [x] **Q5 — Owner loop = Node-shaped drain** (Phase 4 — 2026-07-31)
  - Owner entry: `vj_event_loop_drain_until_idle` / `std.eventLoop.drainUntilIdle`
    — queue checkpoints → `UV_RUN_ONCE` → repeat while nextTick/microtask or
    libuv loop alive.
  - VM host after `vj_vm_run` and native generated `main` return call
    `drain_until_idle` (not queue-only `drain_once`).
  - `std.task` may remain for explicit handles; it must not own Promise
    semantics.
  - Evidence: F-Q5-02 pending timer keeps drain alive; same macrotask checker.

### 8.3 `await` lowering (onto Promise, not waitFor)

- [x] **A1 — Remove `task.waitFor(e, -1)` as semantic end state of `await`**
  (Phase 6 — 2026-07-31)
  - Desugar: `await e` → `promise.awaitValue(e)` (not `task.waitFor`).
  - Runtime: Promise / task→Promise / plain→`resolve`; park via settle
    subscription + future bridge (VM + native fiber).
  - Evidence: `./scripts/checks/language/concurrency/check_vj_await_a1.sh` / `make check-vj-await-a1`
    — lowering machine check + F-A1-01 + Node usage + P4 regression.

- [x] **A2 — `await` plain values via `Promise.resolve`** (Phase 6 — 2026-07-31)
  - Plain → `Promise.resolve`; already-settled await resumes via microtask hop.
  - Owner drain prefers host+microtask idle before libuv timers (Node order).
  - Evidence: `make check-vj-await-a2-a3` — F-A2-01
    `START IN GOT AFTER TIMER` (VM + native).

- [x] **A3 — Rejected Promise at `await` throws via microtask resume**
  (Phase 6 — 2026-07-31)
  - Evidence: F-A3-01 `await promise.reject` + F-A3-02 `await` async throw;
    try/catch; same checker (keeps A1 + Node usage + P4 green).

### 8.4 Stackless activation

- [x] **S1 — VM: park + microtask resume (canonical)**
  (Phase 7 — 2026-07-31)
  - Resume only by draining microtask/Promise jobs, not nested waitFor.
  - Nested `fromAsyncBody` restores outer `active_call` on inner park so
    outer await parks instead of `pump_until_promise_settled`.
  - Evidence: F-S1-01/02 + `make check-vj-await-s1` (keeps A2/A3 + A1 +
    Node usage + P4 green).

- [x] **S2 — Native: stackless end state (fiber interim only)**
  (Phase 9 — 2026-07-31)
  - Product model is Promise + microtask resume (stackless at the language
    layer). Native `mmap` fiber may remain as a **private** host park only;
    public docs must not present fiber as the async/Node model.
  - Evidence: F-S2-01/02 + F-S2-03 claim wall +
    `make check-vj-await-s2` (keeps H1/H2 + S1 green).

### 8.5 Host / entry

- [x] **H1 — `async main` / process lifetime**
  (Phase 8 — 2026-07-31)
  - Pending Promises + libuv handles keep the drain alive (Node-like).
  - Not user-level `task.waitFor` identity (`async main` → `waitSettled` +
    host `drainUntilIdle`).
  - Evidence: F-H1-01/02 + `make check-vj-await-h1-h2`.

- [x] **H2 — Unhandled rejection hook (minimal)**
  (Phase 8 — 2026-07-31)
  - Default: `UnhandledPromiseRejection` on stderr + non-zero exit after
    owner drain (fail-closed).
  - Optional `process.onUnhandledRejection(handler)` suppresses default exit.
  - Evidence: F-H2-01/02 + same checker (keeps S1 + A2/A3 + P* green).

### 8.6 Gates and docs

- [x] **G1 — `make check-vj-async-await-nodejs-mechanism`**
  (Phase 10 — 2026-07-31)
  - Covers Promise API, nextTick/micro/macro ordering, await-on-Promise,
    async→Promise, VM+native, host lifetime, S1/S2 claim wall.
- [x] **G2 — Docs claim wall**
  (Phase 10 — 2026-07-31)
  - `docs/reference/vj-promise-api.md` + language-reference / task-api state
    Node alignment targets; G1 is the “done” gate.

### 8.10 Execution order (do not skip)

1. **Q1** microtask queue + **Q5** drain skeleton  
2. **P1–P3** Promise type/API on that queue  
3. **Q2** nextTick-equivalent + **Q4** queueMicrotask  
4. **Q3** libuv macrotask phase wiring  
5. **P4** async → Promise  
6. **A1–A3** await lowering onto Promise  
7. **S1** VM microtask resume  
8. **H1–H2** lifetime + unhandled rejection  
9. **S2** native stackless  
10. **G1–G2** mechanism gate + docs  

**Phase landing design (implementation detail, fixtures, cross-tests,
evidence commands):**  
`docs/plan/vj-language-promise-event-loop-implementation-design-2026-07-31.md`

That design maps §8 IDs → **Phases 1–10** with per-phase code ownership,
fixture IDs (F-Q*/F-P*/F-A*/F-S*/F-H*), Node oracle cross-tests, VM×native
matrix, and exit criteria. Checkbox authority remains this §8.

**Done means:** every box in §8 checked, G1 green, §7 may then flip to
closed. Until then: **surface usage/parking is not mechanism parity**.

## 9. Promise + queue design contract (Node-aligned)

### 9.1 Promise (public)

```vj
// Target surface (names Node-aligned; module path TBD, e.g. std.promise)
Promise((resolve, reject) => { ... })
promise.then(onFulfilled, onRejected)
promise.catch(onRejected)
promise.finally(onFinally)
Promise.resolve(value)
Promise.reject(reason)
Promise.all(promises)
Promise.race(promises)
Promise.allSettled(promises)
Promise.any(promises)
```

Rules (Node):

- Executor runs synchronously when the Promise is constructed.
- `resolve`/`reject` fulfill at most once; later calls are no-ops.
- Thenables are assimilated (Node/Promises-A+ behavior as in Node).
- Reactions run as **microtasks**, never as inventively sync tails of
  `resolve` (match Node observables with fixtures).

### 9.2 Queue priority (default VJ script host = Node CJS-like)

After the current VJ stack clears (and between macrotask/phase callbacks):

1. Drain **nextTick-equivalent** queue to empty (recursive).  
2. Drain **microtask / Promise-jobs** queue to empty (recursive).  
3. Run the next **macrotask** work from the current libuv phase policy.  

Canonical ordering fixture (must match Node on CJS-like host):

```text
sync
nextTick
promise.then / queueMicrotask / await continuation
timer(0) / setTimeout(0)
setImmediate-equivalent  (vs timer: follow Node rules for the schedule site)
```

### 9.3 Relationship to `std.task`

| Concern | Owner |
|---|---|
| Promise, await, microtasks, nextTick | This contract (§8–§9) |
| Explicit opaque task handles, cancel/close, libuv probes | `std.task` |
| libuv loop backend | libuv track (shared) |

`std.task` must not be the public semantic identity of `async`/`await` once
Promise ships. Bridging task handles ↔ Promise (e.g. wrap a task future as
Promise) is allowed and encouraged for migration.

### 9.4 Non-goals

- Browser-only APIs.  
- Claiming WebIDL Promise identity.  
- CAF/raylib owning Promise scheduling.

# VJ Promise + Event-Loop Implementation Design (Node.js-aligned)

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-31  
**Authority:** `docs/plan/vj-language-async-await-contract-2026-07-31.md` §0.2 / §8 / §9  
**Proposal:** `VJLANG-PROP-2026-07-31-async-await`  
**Status:** design — not implemented  
**Claim wall:** Surface usage/parking is not mechanism parity; do not claim Node.js mechanism completion until the following stages are complete.

This document is the **phase-by-phase landing plan**: what to build, where it
lives, exact evidence, fixtures, cross-tests, and exit criteria. Checkbox
status for P/Q/A/S/H/G items remains owned by the contract §8; this file does
not override those boxes.

---

## 0. Global rules for every phase

### 0.1 Backends (always)

| Lane | Command pattern |
|---|---|
| VM | `$VJ_ARTIFACT_ROOT/bin/vj run <fixture.vj>` |
| Native | `$VJ_ARTIFACT_ROOT/bin/vj build <fixture.vj> --emit exe -o <bin> && <bin>` |
| Both | Required unless a phase explicitly says VM-only scaffolding |

A phase is **not done** until VM and native agree on fixture stdout / exit
codes (and on fail-closed diagnostics where specified).

### 0.2 Node oracle (cross-test)

For **ordering** phases (Q*, P reaction timing, A await timing), keep a
**Node reference script** under `tests/misc/nodejsOracle/` that prints the
same token sequence. CI/local gate compares VJ VM/native token order to
Node (same major line as project docs recommend; record version in the
checker log).

```text
node tests/misc/nodejsOracle/<name>.mjs
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/<name>.vj
# token lines must match exactly
```

If Node version skew changes order, freeze oracle + document Node version in
the checker; do not “fix” VJ to a wrong order.

### 0.3 Evidence checklist (every phase)

1. Focused fixtures green (VM + native).  
2. Phase checker script green (or extension of
   `make check-vj-async-await-nodejs-mechanism` once G1 exists).  
3. Contract §8 matching IDs checked **only after** 1–2.  
4. No claim-wall language in docs that marks Node mechanism “done” early.  
5. Regression: prior async usage checkers still green:
   - `make check-vj-async-await`
   - `make check-vj-async-await-nodejs-semantics`

### 0.4 Proposed module / runtime layout (tentative, semantics fixed)

| Piece | Proposed home |
|---|---|
| Public Promise | `stdlib/std/promise.vj` (+ builtins) |
| Microtask / nextTick queues | `src/runtime/event_loop.cpp` (new) + C API in `include/vj/event_loop.hpp` |
| Drain entry | `vj_event_loop_drain` / host `async main` stay-alive |
| queueMicrotask / nextTick | `stdlib/std/eventLoop.vj` (`async` is a keyword; do not name the module `async`) |
| setImmediate-equivalent | same module as nextTick; libuv check phase |
| Promise native/VM owners | `src/vm/vm_stdlib_promise.cpp`, native symbols in `vj_native_runtime.cpp` |
| Mechanism gate | `scripts/checks/language/concurrency/check_vj_async_await_nodejs_mechanism.sh` |
| Makefile | `check-vj-async-await-nodejs-mechanism` |

Exact filenames may shift; **queue priority and Promise rules must not**.

### 0.5 Shared fixture conventions

- Print **one token per line**, ASCII, deterministic.  
- Prefer `println("T1_SYNC")` style over timing sleeps where order can be
  proven by queue rules alone.  
- For timer vs microtask, use delay `0` / libuv timer(0) and drain once.  
- Failures: exit non-zero + message; do not hang (bounded drain / timeout in
  checker, e.g. 5s).

---

## Phase 1 — Q1 + Q5: Microtask queue + Node-shaped drain skeleton

**Contract IDs:** Q1, Q5  
**Goal:** Host can enqueue and exhaustively drain microtasks; semantic loop
is “turn → microtasks → (later phases empty)” before Promise exists.

### 1.1 Implementation detail

1. Add `VjEventLoop` (thread-local or VM/native owner-scoped):
   - `microtask_queue: deque<callback>`
   - `vj_microtask_enqueue(fn, user_data)`
   - `vj_event_loop_drain_microtasks()` — while queue non-empty, pop and run
     (recursive scheduling allowed; document starvation).
2. Add `vj_event_loop_drain_once()` skeleton:
   ```
   drain_next_tick()      // empty stub returning 0 until Phase 3
   drain_microtasks()
   // macrotask/libuv: no-op or existing uv_pump only as private hook
   ```
3. Wire VM host and native runtime to call drain at:
   - end of top-level script turn (before process exit decision)
   - after each macrotask callback (later phases fill this in)
4. Temporary test-only builtin `_microtask_enqueue(fn)` **or** early
   `queueMicrotask` stub used only by Phase 1 fixtures (prefer real Q4 name
   if cheap; otherwise private builtin removed in Phase 3).

### 1.2 Tests / fixtures

| ID | File | Asserts |
|---|---|---|
| F-Q1-01 | `tests/misc/testMicrotaskOrderBasic.vj` | sync prints before microtask; two microtasks FIFO |
| F-Q1-02 | `tests/misc/testMicrotaskNested.vj` | microtask enqueues another; both run before exit |
| F-Q5-01 | `tests/misc/testEventLoopDrainOnce.vj` | calling drain runs pending microtasks exactly once set |

### 1.3 Cross-tests

- VM + native for F-Q1-01/02.  
- Optional C++ unit test for queue FIFO in `tests/runtime/test_event_loop.cpp`
  if enqueue is reachable without full VJ (recommended).

### 1.4 Exit criteria

- [x] Drain does not require `task.waitFor`.  
- [x] Nested microtasks drain before process exit.  
- [x] Contract **Q1** checked (2026-07-31); **Q5** left open until Phase 4
  (Q3) wires libuv into the same drain.

**Status:** Phase 1 complete. Next: Phase 2 (P1–P3 Promise).

### 1.5 Evidence command (interim)

```bash
./scripts/checks/language/concurrency/check_vj_event_loop_microtask.sh
make check-vj-event-loop-microtask
# later folded into check_vj_async_await_nodejs_mechanism.sh
```

---

## Phase 2 — P1–P3: Public Promise on the microtask queue

**Contract IDs:** P1, P2, P3  
**Depends on:** Phase 1 (Q1)

### 2.1 Implementation detail

1. Runtime `VjPromise` object: state, result/reason, reaction lists.  
2. Settling (`resolve`/`reject`):
   - first settle wins; later no-ops  
   - schedule each reaction via `vj_microtask_enqueue`  
3. Constructor executor runs **synchronously**.  
4. `then`/`catch`/`finally`:
   - return a new Promise  
   - onFulfilled/onRejected errors reject the derived Promise  
   - `finally` passes through value/reason (Node)  
5. Thenable assimilation: if resolve(x) and x has callable `then`, adopt it
   (Node). Minimal thenable fixture required.  
6. Statics: `resolve`, `reject`, `all`, `race`, `allSettled`, `any` with Node
   empty-array / rejection rules.  
7. Expose to VJ as global `Promise` or `std.promise` re-export — **one** public
   path; document in language reference.

### 2.2 Tests / fixtures

| ID | File | Asserts |
|---|---|---|
| F-P1-01 | `tests/misc/testPromiseResolveReject.vj` | fulfill/reject; double settle ignored |
| F-P1-02 | `tests/misc/testPromiseExecutorSync.vj` | side effect in executor before `then` scheduled |
| F-P2-01 | `tests/misc/testPromiseThenCatchFinally.vj` | chain values + finally pass-through |
| F-P2-02 | `tests/misc/testPromiseThenableAdopt.vj` | thenable resolve adopts |
| F-P2-03 | `tests/misc/testPromiseReactionMicrotask.vj` | `then` body after sync, before timer(0) |
| F-P3-01 | `tests/misc/testPromiseStaticResolveReject.vj` | |
| F-P3-02 | `tests/misc/testPromiseAll.vj` | empty → fulfilled `[]`; rejection short-circuit |
| F-P3-03 | `tests/misc/testPromiseRace.vj` | |
| F-P3-04 | `tests/misc/testPromiseAllSettled.vj` | |
| F-P3-05 | `tests/misc/testPromiseAny.vj` | AggregateError-like / documented VJ error shape |

### 2.3 Cross-tests

- VM + native all F-P*.  
- **Node oracle:** `nodejsOracle/promiseThenBeforeTimer.mjs` vs F-P2-03 tokens.  
- Negative: resolve with throwing thenable; match Node failure mode.

### 2.4 Exit criteria

- [x] **P1** checked (2026-07-31): create/settle-once/sync executor via
  `std.promise` + `make check-vj-promise-p1`.  
- [x] **P2** checked (2026-07-31): then/catchError/finallyDo + microtask
  reactions + Promise-handle thenable adopt via `make check-vj-promise-p2`.  
- [x] **P3** checked (2026-07-31): statics + tagged Promise objects via
  `make check-vj-promise-p3`.  
- [x] No dependency on `task.spawn` for Promise itself (P1).

---

## Phase 3 — Q2 + Q4: nextTick + queueMicrotask

**Contract IDs:** Q2, Q4  
**Depends on:** Phase 1–2

### 3.1 Implementation detail

1. `next_tick_queue` on `VjEventLoop`.  
2. Drain order in `vj_event_loop_drain_once`:
   ```
   while next_tick non-empty: run one (allow re-entry)
   while microtask non-empty: run one
   ```
3. APIs:
   - `process.nextTick(fn)` or `std.async.nextTick(fn)` — document name  
   - `queueMicrotask(fn)`  
4. Default host policy: **CJS-like** (nextTick before Promise jobs).

### 3.2 Tests / fixtures

| ID | File | Asserts |
|---|---|---|
| F-Q2-01 | `tests/misc/testNextTickBeforePromise.vj` | order: sync, nextTick, then |
| F-Q2-02 | `tests/misc/testNextTickNested.vj` | nested nextTick before microtasks |
| F-Q4-01 | `tests/misc/testQueueMicrotask.vj` | queueMicrotask with then: FIFO among microtasks |
| F-Q2-Q4-01 | `tests/misc/testNextTickVsMicrotaskMatrix.vj` | full token matrix |

### 3.3 Cross-tests

- Node oracle `nodejsOracle/nextTickVsPromise.mjs`.  
- VM + native.  
- Document intentional starvation: unbounded nextTick prevents timers
  (`tests/misc/testNextTickStarvationDoc.vj` optional; checker timeout).

### 3.4 Exit criteria

- [x] **Q2, Q4** checked (2026-07-31): `std.eventLoop.nextTick` +
  `queueMicrotask`; drain checkpoints match Node oracle via
  `make check-vj-event-loop-nexttick`.  
- [x] Token order matches Node oracle (F-Q2-Q4-01).

---

## Phase 4 — Q3 + Q5 complete: libuv macrotask phases in the drain

**Contract IDs:** Q3, Q5  
**Depends on:** Phase 3

### 4.1 Implementation detail

1. Integrate libuv run into drain:
   ```
   drain_next_tick()
   drain_microtasks()
   uv_run(UV_RUN_NOWAIT) or phase-scoped pump
   // after each JS-visible macrotask callback: nextTick + microtasks again
   ```
2. Map product APIs:
   - timers → libuv timer (reuse `task.timer` / add `setTimeout`)  
   - check → `setImmediate`-equivalent  
   - poll/IO → existing libuv IO when present  
   - close → when handles close  
3. Between two timer callbacks, microtasks from the first must run before the
   second (Node).

### 4.2 Tests / fixtures

| ID | File | Asserts |
|---|---|---|
| F-Q3-01 | `tests/misc/testTimerAfterMicrotask.vj` | then before timer(0) |
| F-Q3-02 | `tests/misc/testImmediatePhase.vj` | setImmediate vs timer order at schedule site (Node rules) |
| F-Q3-03 | `tests/misc/testMacrotaskInterleavedMicrotasks.vj` | microtasks between two timers |
| F-Q3-04 | `tests/misc/testIoCompletionMicrotask.vj` | if TCP/UDP loopback available: IO cb then microtask before next macro |
| F-Q5-02 | `tests/misc/testEventLoopDrainAlive.vj` | pending timer keeps drain until fired |

### 4.3 Cross-tests

- Node oracle for F-Q3-01/02/03.  
- VM + native.  
- Skip IO row in environments without libuv with explicit `SKIP` — not a pass.

### 4.4 Exit criteria

- [x] **Q3, Q5** checked (2026-07-31): `setTimeout` / `setImmediate` +
  `drainUntilIdle`; `make check-vj-event-loop-macrotask` (F-Q3-01/02/03 +
  F-Q5-02) VM + native. F-Q3-04 IO row deferred (existing task probes cover
  libuv IO admission separately).  
- [x] Semantic owner loop is drain (`drain_until_idle`), not sleep-spin
  waitFor (await→Promise still open as A1–A3).

---

## Phase 5 — P4: `async` returns Promise

**Contract IDs:** P4  
**Depends on:** Phase 2, Phase 4 (drain for stay-alive)

### 5.1 Implementation detail

1. Change semantic desugar of `async func`:
   - Create Promise  
   - Run body; `return v` → `resolve(v)`; throw → `reject`  
   - First `await` suspends body; Promise already returned to caller  
2. Remove user-visible identity with `task.spawn` (internal bridge to libuv
   via Promise OK).  
3. `async main`: host drains event loop until main Promise settles (Phase 8
   may refine; minimal drain loop allowed here).

### 5.2 Tests / fixtures

| ID | File | Asserts |
|---|---|---|
| F-P4-01 | `tests/misc/testAsyncReturnsPromise.vj` | typeof/isPromise; caller continues before post-await body |
| F-P4-02 | `tests/misc/testAsyncRejectsPromise.vj` | throw in async rejects; `.catch` sees reason |
| F-P4-03 | `tests/misc/testAsyncPromiseThen.vj` | `async f().then(...)` without await |

### 5.3 Cross-tests

- VM + native.  
- Nested `await asyncFn()` / `testAsyncAwaitNodejsSemantics.vj` moves to
  Phase 6 (A1) — after P4, `async` returns Promise so waitFor-based await
  cannot consume those results until await lowers onto Promise.
- Node oracle for “caller before await continuation” token order (F-P4-01).

### 5.4 Exit criteria

- [x] P4 checked (`make check-vj-promise-p4` — F-P4-01..03 VM + native).  
- [x] Docs: async returns Promise via `fromAsyncBody`, not task handle.

---

## Phase 6 — A1–A3: `await` lowers onto Promise

**Contract IDs:** A1, A2, A3  
**Depends on:** Phase 5

### 6.1 Implementation detail

1. Replace `await e` → `task.waitFor(e,-1)` desugar with:
   - `PromiseResolve(e)`  
   - attach continuation / park activation  
   - resume via microtask when settled  
2. Machine proof: script or IR dump check that async bodies do not call
   `waitFor` for language await (allow internal drain APIs).  
3. Plain values: `await 1` ≡ `await Promise.resolve(1)`.  
4. Rejection: throw into active `try`/`catch` on resume.

### 6.2 Tests / fixtures

| ID | File | Asserts |
|---|---|---|
| F-A1-01 | `tests/misc/testAwaitNotWaitFor.vj` | behavior + optional IR/checker |
| F-A2-01 | `tests/misc/testAwaitPlainValue.vj` | `await 1` / `await "x"` |
| F-A3-01 | `tests/misc/testAwaitRejectedPromise.vj` | try/catch |
| F-A3-02 | `tests/misc/testAwaitAsyncThrow.vj` | await rejecting async |
| F-A-CTL | update `testAsyncAwaitControlFlow.vj` | still green on new lowering |

### 6.3 Cross-tests

- VM + native.  
- Node oracle for await plain + reject.  
- Checker: `scripts/checks/language/concurrency/check_vj_await_lowering_not_waitfor.py` (AST/bytecode).

### 6.4 Exit criteria

- [x] A1 checked (`make check-vj-await-a1`).  
- [x] A2–A3 checked (`make check-vj-await-a2-a3`).  
- [x] Lowering claim wall for A1: await ≠ waitFor identity (machine check).

---

## Phase 7 — S1: VM park + microtask resume

**Contract IDs:** S1  
**Depends on:** Phase 6

### 7.1 Implementation detail

1. Keep VM frame park; resume **only** from microtask job that completes the
   awaited Promise.  
2. Forbid nested cooperative `waitFor` path when
   `vj_vm_can_await_suspend` / Promise await is active.  
3. Ensure outer host drain (not sync waitFor) pumps uv + microtasks.

### 7.2 Tests / fixtures

| ID | File | Asserts |
|---|---|---|
| F-S1-01 | `tests/misc/testVmAwaitMicrotaskResume.vj` | multi-await; no busy spin |
| F-S1-02 | `tests/misc/testVmAwaitNestedAsync.vj` | async→async Promise chain |

### 7.3 Cross-tests

- VM required; native covered in Phase 9.  
- Stress: many pending Promises + timers.

### 7.4 Exit criteria

- [x] S1 checked (`make check-vj-await-s1`; nested `active_call` restore).

---

## Phase 8 — H1–H2: Process lifetime + unhandled rejection

**Contract IDs:** H1, H2  
**Depends on:** Phase 5–7

### 8.1 Implementation detail

1. Process stays alive while:
   - unsettled Promises that keep the loop alive (define: at least those
     with reactions / async main / active libuv handles)  
   - active libuv handles  
2. `async main` Promise: drain until settled; exit code from reject/resolve.  
3. Unhandled rejection:
   - default: report + non-zero exit (or documented Node-like warn — **pick
     fail-closed for product binaries**)  
   - optional `process.onUnhandledRejection(handler)` thin API  

### 8.2 Tests / fixtures

| ID | File | Asserts |
|---|---|---|
| F-H1-01 | `tests/misc/testAsyncMainDrain.vj` | timer await without user waitFor |
| F-H1-02 | `tests/misc/testPendingPromiseKeepsAlive.vj` | |
| F-H2-01 | `tests/misc/testUnhandledRejectionDefault.vj` | expect non-zero / message |
| F-H2-02 | `tests/misc/testUnhandledRejectionHook.vj` | hook sees reason |

### 8.3 Cross-tests

- VM + native.  
- Must not hang: checker timeout.

### 8.4 Exit criteria

- [x] H1, H2 checked (`make check-vj-await-h1-h2`).

---

## Phase 9 — S2: Native stackless end state

**Contract IDs:** S2  
**Depends on:** Phase 6–8

### 9.1 Implementation detail

1. Native `async`/`await` must use stackless continuation or Promise
   state-machine lowering in codegen (LLVM), not product-documented fibers.  
2. Fiber may remain temporarily as private impl **only if** all mechanism
   fixtures pass with identical tokens; plan must still delete fiber from
   docs and prefer true stackless.  
3. Preferred: codegen emits state machine / continuation points at await;
   runtime only schedules Promise reactions.

### 9.2 Tests / fixtures

| ID | File | Asserts |
|---|---|---|
| F-S2-01 | reuse F-A* / F-P4* / F-Q* on **native** | token parity with VM |
| F-S2-02 | `tests/misc/testNativeAwaitDeepStack.vj` | deep sync calls + await still OK |
| F-S2-03 | `scripts/checks/language/check_vj_native_async_not_fiber_product.py` | docs/code claim wall: no “fiber is the async model” |

### 9.3 Cross-tests

- Full mechanism suite VM vs native diff.  
- Optional: compare stack usage / no mmap fiber allocation on Promise-only
  programs (runtime counter).

### 9.4 Exit criteria

- [x] S2 checked (`make check-vj-await-s2`; fiber private interim only).  
- [x] Language reference does not describe fiber as Node mechanism.

---

## Phase 10 — G1–G2: Mechanism gate + docs

**Contract IDs:** G1, G2  
**Depends on:** Phases 1–9

### 10.1 Implementation detail

1. `scripts/checks/language/concurrency/check_vj_async_await_nodejs_mechanism.sh`:
   - runs all F-* fixtures VM + native  
   - runs Node oracles where listed  
   - runs await-not-waitFor machine check  
   - runs existing usage checkers as regression  
2. `make check-vj-async-await-nodejs-mechanism`  
3. Docs:
   - `docs/reference/vj-promise-api.md` (new)  
   - update language-reference, task-api, contract §7 → closed only when green  
4. Complexity / grammar / camelCase gates if new keywords/APIs require.

### 10.2 Master fixture inventory (gate must include)

| Suite | Fixtures |
|---|---|
| Queues | F-Q1-*, F-Q2-*, F-Q3-*, F-Q4-*, F-Q5-* |
| Promise | F-P1-*, F-P2-*, F-P3-*, F-P4-* |
| Await | F-A1-*, F-A2-*, F-A3-*, F-A-CTL |
| VM/Native | F-S1-*, F-S2-* |
| Host | F-H1-*, F-H2-* |
| Regression | existing async-await usage + outside-async negative |

### 10.3 Cross-test matrix (G1)

| Axis | Cases |
|---|---|
| Backend | VM × native |
| Oracle | VJ tokens == Node tokens (ordering suite) |
| API | Promise statics × then/catch/finally |
| Await | plain / Promise / async / rejected |
| Queues | nextTick × microtask × timer(0) × immediate |
| Control flow | for + try/catch await (updated) |
| Lifetime | async main drain; unhandled rejection |
| Negative | await outside async; double settle ignored |

### 10.4 Exit criteria

- [x] G1, G2 checked (`make check-vj-async-await-nodejs-mechanism`).  
- [x] Contract §7 flipped to **Closed**.  
- [x] Proposal acceptance item 6 checked (mechanism gate green).

---

## 11. Phase dependency graph

```text
Phase1 (Q1) ──► Phase2 (P1–P3) ──► Phase3 (Q2,Q4) ──► Phase4 (Q3,Q5)
                                                              │
                                                              ▼
                                                         Phase5 (P4)
                                                              │
                                                              ▼
                                                         Phase6 (A1–A3)
                                                              │
                                              ┌───────────────┼───────────────┐
                                              ▼               ▼               ▼
                                         Phase7 (S1)    Phase8 (H1–H2)   (native prep)
                                              │               │               │
                                              └───────────────┴───────► Phase9 (S2)
                                                                          │
                                                                          ▼
                                                                     Phase10 (G1–G2)
```

---

## 12. Suggested commit / PR slicing (when user asks to commit)

One phase → one evidence → one commit (or one PR), matching contract IDs in
the message subject, e.g. `async: Phase 1 microtask queue (Q1)`.

Do not bundle Phase 9 native stackless with Phase 2 Promise API.

---

## 13. Open decisions (do not block Phase 1)

| Topic | Default for landing | Needs owner only if changed |
|---|---|---|
| Module path for Promise | `std.promise` + global `Promise` alias | rename |
| nextTick API path | `std.process.nextTick` | rename |
| Unhandled rejection default | fail process (non-zero) | warn-only |
| `Promise.any` error type | dedicated AggregateError-like or array reason | shape |
| ESM vs CJS microtask/nextTick top-level quirk | **CJS-like for all .vj** | ESM policy proposal |

---

## 14. Immediate next action

Start **Phase 1**: implement `VjEventLoop` microtask queue + drain skeleton,
add F-Q1-01/02, VM+native checker script, then check contract **Q1** (leave
Q5 open until Phase 4).

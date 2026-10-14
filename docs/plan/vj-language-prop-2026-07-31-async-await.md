# VJ Language Change Proposal — `async` / `await` syntax

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Proposal id:** `VJLANG-PROP-2026-07-31-async-await`  
**Owner:** VJ language foundation  
**Status:** accepted (2026-07-31)  
**Linked foundation gate:** `VJLANG-FOUNDATION-016` /
`docs/plan/vj-language-foundation-change-gate-2026-07-29.md`  
**Process:** `VJLANG-LT-042` /
`docs/plan/vj-language-change-proposal-process-2026-07-30.md`

## 1. Product problem and reproducing fixture (`042.1`)

- [x] Product lane: **server** (primary), with the same sequential dependency
  pattern also appearing in **compiler-tool** batch stages and **game**
  resource-load pipelines.
- [x] Problem statement: Product handlers need multi-step asynchronous work
  with ordinary control flow (`if` / `for` / `try`), cancel-scoped cleanup, and
  failure propagation that reads like synchronous code. The shipped
  `std.task` library can admit and wait on opaque handles, but each dependent
  step forces explicit `spawn` + `waitFor` + `close` ceremony, breaks natural
  loop bodies (no frame suspension), and makes timeout/`0` result ambiguity a
  caller burden. Prior accepted proposals
  (`VJLANG-PROP-2026-07-30-libuv-async-bridge`,
  `VJLANG-PROP-2026-07-30-caf-actor-mailbox`) intentionally deferred
  `async`/`await` until library pressure was demonstrated.
- [x] Reproducing fixtures:
  - **Library pressure (still valid ceremony baseline):**
    `tests/misc/testAsyncAwaitLibraryPressure.vj` — three-step server pipeline
    via `spawn`/`waitFor`/`close`.
  - **Negative (post-accept):**
    `tests/misc/testAsyncAwaitOutsideAsync.vj` — `await` outside `async`.
  - **Positive product:**
    `tests/misc/testAsyncAwaitServerPipeline.vj` — same pipeline with
    `async`/`await` on the Promise + event-loop model (`std.task` remains
    orthogonal).

## 2. Library/API alternative analysis (`042.2`)

- [x] Alternatives considered:
  1. Keep only `std.task.spawn` / `waitFor` / `spawnOpts` / libuv timers —
     already shipped (Stage One + CWAVE-002 + libuv bridge).
  2. Deeper stdlib helpers (`task.sequence`, promise-style chaining modules) —
     still cannot suspend an ordinary `for`/`try` frame; they invent a second
     control-flow dialect in library form.
  3. CPS / callback rewriting in user code — rejected; forces product authors
     to maintain state machines by hand.
  4. Host-only async (C++/libuv from FFI) — leaves VJ product code unable to
     express the pipeline in-language.
- [x] Why they fail without new language surface: VJ cannot suspend and resume
  a function activation record from a library call. Without syntax (or an
  equally invasive compiler transform triggered by attributes), dependent async
  steps cannot appear inside ordinary loops/branches while preserving
  structured cancellation and thrown-error propagation. This is not
  convenience sugar for a single wait; it is control-flow surface the library
  cannot own.
- Rejected: “add `async`/`await` because other languages have it” without the
  server pipeline / cancel-scope product pressure above.

## 3. Impact analysis (`042.3`)

| Surface | Analysis |
|---|---|
| Syntax / grammar | New keywords `async` (function/modifier) and `await` (prefix expression). Must update grammar inventory, RD/LL(*), editor Text, camelCase docs. Complexity budget: two keywords + function coloring; no Promise type in v1. |
| Types / semantics | `async func` returns a task-compatible awaitable (opaque handle or thin sugar over `std.task`). Prefer lowering to existing task ABI rather than a second runtime object. No implicit `any`. |
| Runtime | Lower `await` to owner-safe wait/pump on the existing task bridge; preserve cancel/close ownership from task contracts. No worker-thread execution of VJ frames. |
| VM / native | Mandatory parity: same lowering on both backends; extend VM/native parity matrix row for `async`/`await`. |
| Diagnostics | Clear errors for `await` outside `async`, awaiting non-awaitable, and cancelled/failed tasks. |
| Formatter | `vjfmt` rules for `async func` and `await expr`; no silent desugaring that hides breaks. |
| Editor | Keyword highlighting + completion; grammar contract check. |
| Documentation | Language reference, `vj-task-api.md` relationship (“syntax lowers to task”), claim wall: not a Web Promise identity. |
| Migration | Additive keywords; today `async`/`await` are ordinary identifiers in failing programs — harden as keywords (hard break for any code using them as names; inventory required). Cite `043` if identifier collisions appear in tree. |

## 4. Tests (`042.4`)

- [x] Positive (planned): sequential await pipeline; await in `for`; await in
  `try`/`catch` with failure propagation.
- [x] Negative (planned + current): `await` outside `async`; await non-task;
  current `testAsyncAwaitSyntaxRejected.vj` until keywords land.
- [x] Cross-module (planned): `async` export from a library module awaited by
  importer.
- [x] VM/native parity (planned): focused checker
  `scripts/checks/language/concurrency/check_vj_async_await_vm_native.sh`.
- [x] Product-shaped (planned): server pipeline fixture replacing the library
  pressure case.

## 5. Foundation change gate checklist (`042.5`)

- [x] All eight gate fields addressed in §§1–4 and this section
- [x] Focused verification command (process audit now):
  `make check-vj-stage-five-change-proposal-process`  
  Implementation gate (after accept):
  `make check-vj-async-await` / `./scripts/checks/language/concurrency/check_vj_async_await_vm_native.sh`
- [x] Owning contract document (planned):
  `docs/plan/vj-language-async-await-contract-2026-07-31.md` (created on accept)
- [x] Independent change record: implementation + `make check-vj-async-await`
  (commit when requested)

## 6. Decision

- Decision: **accepted** (owner 2026-07-31)
- **Hard rule (owner, non-negotiable):** VJ `async`/`await` **usage must match
  Node.js** — same declaration/call/`await`/control-flow usage;
  suspend at `await`; libuv-driven completion. See contract §0 in
  `docs/plan/vj-language-async-await-contract-2026-07-31.md`.
- Rationale: Library-first (`std.task`, libuv, mailbox) proved ceremony
  pressure; syntax is justified, but the end state is Node-like control flow
  on the libuv track — **not** permanent `spawn`/`waitFor` sugar.
- Out of scope: browser/DOM-only APIs, `async` arrow sugar wave,
  channels/actors syntax (CAF track), automatic thread migration of VJ frames,
  raylib host semantics.
- **In scope (owner 2026-07-31):** Node-aligned public **Promise** +
  **nextTick / microtask / macrotask (libuv)** queues — see contract §0.2 /
  §8–§9. This amends the earlier “no Promise type” interim wording.
- Interim await policy (keywords only): `waitFor(e, -1)` sugar exists today and
  is **explicitly incomplete** vs the Node target.

## 7. Acceptance criteria (implementation, post-accept)

1. [x] Keywords reserved; negative fixture is
   `tests/misc/testAsyncAwaitOutsideAsync.vj`.
2. [x] Interim lowering reuses task ownership (spawn/wait sugar) — **not**
   contract closure.
3. [x] Interim VM + native green on `make check-vj-async-await`.
4. [x] Docs + editor grammar / complexity budget updated; claim wall forbids
   Web-Promise identity claims.
5. [x] **Node usage + libuv (shape/park):** `async main`, sequential `await`,
   `await task.timer`, `for`/`try`/`catch`, VM park + native fiber;
   `make check-vj-async-await-nodejs-semantics` green. **Not** mechanism
   closure (contract §0.1).
6. [x] **Node.js mechanism parity:** contract §8–§9 + Phases 1–10 evidenced;
   `make check-vj-async-await-nodejs-mechanism` green; contract §7 **Closed**.
   Claim wall retained in language-reference + `vj-promise-api.md`.
7. [x] Independent commits: pending user request.

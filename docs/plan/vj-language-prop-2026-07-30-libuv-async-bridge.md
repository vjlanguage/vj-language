# VJ Language Change Proposal — libuv async / IO bridge

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Proposal id:** `VJLANG-PROP-2026-07-30-libuv-async-bridge`  
**Owner:** VJ language foundation (draft)  
**Status:** **accepted** (2026-07-30)  

**Linked foundation gate:** `VJLANG-FOUNDATION-016` /
`docs/plan/vj-language-foundation-change-gate-2026-07-29.md`  
**Process:** `VJLANG-LT-042` /
`docs/plan/vj-language-change-proposal-process-2026-07-30.md`

## 1. Product problem and reproducing fixture (`042.1`)

- Product lane: server + tool
- Problem statement: Product code needs timers, non-blocking IO admission, and
  worker offload beyond today’s owner-pumped `std.task` without inventing
  `async`/`await` syntax.
- Reproducing fixture path (planned):
  `tests/misc/testLibuvTaskBridgeTimers.vj` (timer + cancel + close; VM/native)

## 2. Library/API alternative analysis (`042.2`)

- Selected: [libuv/libuv](https://github.com/libuv/libuv) (~27k) — C ABI,
  timers, threadpool, TCP/UDP.
- Alternatives considered and not selected for this track:
  - Folly (~30k) — heavier C++ graph; rejected as first dependency
  - Asio — template-heavy; poor thin C ABI
  - Keep only current executor — insufficient for portable IO loop ownership
- Why libuv: owner-selected; matches VJ public C ABI and release-bundle budget.

## 3. Impact analysis (`042.3`)

- Syntax / grammar: **none** in library bridge
- Types / semantics: camelCase stdlib or native module surface only
- Runtime: bridge into existing task/future ownership; no second GC world
- VM / native: identical timer/cancel/close observables
- Diagnostics / docs / naming: camelCase; claim wall unchanged
- Migration: additive

## 4. Tests (`042.4`)

- Positive: timer fires once; threadpool job returns value
- Negative: cancel before fire; double-close fails closed
- Cross-module + VM/native parity + optional Stage Four server timer case

## 5. Foundation change gate checklist (`042.5`)

- [x] Gate fields addressed (draft)
- [x] Focused verification command: `make check-vj-libuv-task-bridge` / `./scripts/checks/language/check_vj_libuv_task_bridge.sh`
- [x] Owning surface: `std.task.timer` + `src/stdlib/task_libuv.*` (submodule sources)
- [ ] Independent change record: pending owner commit

## 6. Decision

- Decision: **accepted — libuv is the async/IO integration library**
- Rationale: owner selection; C ABI fit; no `async`/`await` syntax in this proposal.
- Execution order: after raylib `HOST-001`/`002` Phase A, unless owner reorders.

## 7. Phase A evidence (timers)

- API: `std.task.timer(delayMs)` returns a task handle that resolves to `1`.
- Cancel before fire and double-close fail-closed match the existing task API.
- Fixture: `tests/misc/testLibuvTaskBridgeTimers.vj` (marker `LIBUV-001 task timer bridge ok`).
- Build: submodule sources via `addLibuvSources` / `libvj_libuv.a` (never Homebrew).

## 8. Phase B evidence (threadpool)

- API: `std.task.poolResult(result)` queues a libuv threadpool job that resolves
  to the integer `result`. Worker threads never execute VJ callables.
- Cancel before settle and double-close fail-closed match the task API.
- Fixture: `tests/misc/testLibuvTaskBridgePool.vj` (marker `LIBUV-002 task poolResult bridge ok`).
- Gate: `make check-vj-libuv-task-bridge` (timer + poolResult + TCP/UDP, VM + native).

## 9. Phase C evidence (TCP/UDP loopback)

- API: `std.task.tcpLoopback()` / `std.task.udpLoopback()` resolve to `1` after a
  successful 127.0.0.1 probe on the shared libuv loop (not a full socket API).
- Cancel/close fail-closed; no VJ callables on IO threads.
- Fixture: `tests/misc/testLibuvTaskBridgeNet.vj` (marker `LIBUV-003 task tcp/udp loopback ok`).
- Product-shaped `std.net` sockets remain the public handle surface; this phase
  proves libuv network admission under `std.task`.

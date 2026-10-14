# VJ Language Change Proposal — CAF actor / mailbox bridge

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Proposal id:** `VJLANG-PROP-2026-07-30-caf-actor-mailbox`  
**Owner:** VJ language foundation (draft)  
**Status:** **accepted** (2026-07-30)  

**Linked foundation gate:** `VJLANG-FOUNDATION-016`  
**Process:** `VJLANG-LT-042`

## 1. Product problem and reproducing fixture (`042.1`)

- Product lane: server (and optionally game simulation)
- Problem statement: Products need isolated mailbox-style message passing with
  explicit ownership/close, without adding `actor`/`channel` syntax yet.
- Reproducing fixture path (planned):
  `tests/misc/testCafActorMailboxPingPong.vj`

## 2. Library/API alternative analysis (`042.2`)

- Selected: [actor-framework/actor-framework](https://github.com/actor-framework/actor-framework)
  (CAF, ~3.4k) — dedicated mature C++ actor framework.
- Alternatives considered and not selected:
  - NoahGameFrame (~4.1k) — larger game-server stack; owner declined
  - sobjectizer / cpp-rotor — lighter but not the owner pick
  - Tiny mpsc header-only repos — immature
- Phase A: VJ mailbox API shape on/near `std.task` (send/receive/close).
- Phase B: CAF-backed implementation behind that API.

## 3. Impact analysis (`042.3`)

- Syntax / grammar: **none** until library API is proven insufficient
- Types / semantics: mailbox/actor handles; ownership and close contracts
- Runtime: messages are values; no implicit shared mutable actor state
- VM / native parity on ping/pong + cancel/close
- Docs / naming: camelCase; claim wall unchanged

## 4. Tests (`042.4`)

- Positive: ping/pong across two mailboxes/actors
- Negative: send-after-close fails closed
- Cross-module + VM/native + optional product admission case

## 5. Foundation change gate checklist (`042.5`)

- [x] Gate fields addressed (draft)
- [x] Focused verification: `make check-vj-caf-mailbox-api` (Phase A API shape + Phase B CAF)
- [x] Owning surface: `stdlib/std/mailbox.vj` + `src/stdlib/mailbox_bridge.*`
- [ ] Independent change record: pending owner commit

## 6. Decision

- Decision: **accepted — CAF is the actor integration library**
- Rationale: owner selection; dedicated actor framework vs game-server monorepo.
- Execution order: after mailbox API shape and after libuv Phase A, unless owner reorders.

## 7. Phase A evidence (API shape)

- API: `std.mailbox` `create` / `send` / `tryReceive` / `close` / `isMailbox`
- Messages: integers in Phase A (value expansion with CAF in Phase B)
- Fixture: `tests/misc/testCafActorMailboxPingPong.vj` (marker `CAF-001 mailbox API shape ping/pong ok`)
- Backend then: in-process owner-thread queue (API freeze only)
- Syntax: no `actor` / `channel` keywords

## 8. Phase B evidence (CAF-backed)

- Backend: CAF `event_based_actor` per mailbox via `libcaf_core` built from
  `third_party/vendor/actor-framework` (`scripts/build/tooling/build_vj_caf_core.sh`,
  `$VJ_ARTIFACT_ROOT/lib/libcaf_core.a`)
- `send` uses `caf::anon_mail(...).send(actor)` and waits for actor enqueue
  (API remains fail-closed / synchronous from VJ)
- `tryReceive` / `close` / `isMailbox` preserve Phase A contracts
- Gate: `make check-vj-caf-mailbox-api` (VM + native + `libcaf_core.a` present)
- Syntax: still no `actor` / `channel` keywords


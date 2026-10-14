# VJ Language Change Proposal — raylib game host (SDL optional)

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Proposal id:** `VJLANG-PROP-2026-07-30-raylib-sdl-host`  
**Owner:** VJ language foundation  
**Status:** **accepted** (2026-07-30)  
**Linked foundation gate:** `VJLANG-FOUNDATION-016`  
**Process:** `VJLANG-LT-042`  
**Unblocks deferred ids:** `HOST-001` … `HOST-005` (Phase A: raylib only)

## 1. Product problem and reproducing fixture (`042.1`)

- Product lane: game
- Problem statement: Headless Stage Four fixtures prove logic; products need
  a real host backend for window / input / draw (and later audio).
- Reproducing fixture (planned):
  `tests/misc/testRaylibHostWindowInput.vj`

## 2. Library/API alternative analysis (`042.2`)

- **Phase A selected:** [raysan5/raylib](https://github.com/raysan5/raylib)
  (~34k) via git submodule `third_party/vendor/raylib` (source build only;
  no Homebrew/system package path).
- **Deferred optional:** [libsdl-org/SDL](https://github.com/libsdl-org/SDL)
  (~16k) — industrial window / input / audio as a possible second backend.
  Not required for first host acceptance; if reopened, also submodule + source.
- Sibling Phase A submodules (must remain): `third_party/vendor/libuv`,
  `third_party/vendor/actor-framework`.
- Why not both hosts in Phase A: dual packaging/CI/ABI cost without product pressure.

## 3. Impact analysis (`042.3`)

- Syntax / grammar: **none** (host FFI / native modules only)
- Types / semantics: host handle ownership; use-after-close fails closed
- Runtime / GC: OS window/audio handles are not GC-managed
- Documentation: must restate **no FPS / hard-RT guarantee**
- Migration: additive optional backend

## 4. Tests (`042.4`)

- Positive: raylib window open / poll / close; input snapshot
- Negative: double-close / use-after-close
- Product-shaped optional host flag on Stage Four game fixture
- Gates must forbid FPS/hard-RT claims in docs

## 5. Foundation change gate checklist (`042.5`)

- [x] Gate fields addressed
- [x] Focused verification: `make check-vj-raylib-host` (VM + native observed pass)
- [x] Owning contract: `HOST-001`..`004` marked done in deferred record
- [ ] Independent change record: pending owner commit

## 6. Decision

- Decision: **accepted — Phase A host backend is raylib**
- SDL: documented optional second backend; out of Phase A scope
- Rationale: owner choice; lowest cost path to `HOST-001`/`002`

## 7. Phase A evidence

- `HOST-001`..`003`: unit fixtures under `tests/misc/testRaylibHost{Window,Input,Audio}.vj`
- `HOST-004`: combined product fixture `tests/misc/testRaylibHostProduct.vj`
- Gate: `make check-vj-raylib-host` (VM + native)
- Remaining deferred: none for `HOST-001`..`005` (raylib host track closed;
  portable promotion remains a future `RLS` task per HOST-005 decision)

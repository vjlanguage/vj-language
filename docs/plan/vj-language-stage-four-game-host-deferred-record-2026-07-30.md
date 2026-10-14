# VJ Stage Four — Game Host Integration Deferred Record

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-033.5`  
**Status:** Finite deferred record chosen instead of a fake/incomplete host
integration fixture. Completes `VJLANG-LT-033`.

## Decision

Do **not** ship a placeholder graphics/audio/input integration fixture that
cannot bind a real host backend in this environment. Keep headless
`031`/`032` fixtures as the executable Stage Four game proof, and defer host
backends to a future owner task with a real platform target.

## Deferred items (finite)

| ID | Deferred work | Unblocks when |
|---|---|---|
| `HOST-001` | Implement one `HostWindow`+`HostGfx` backend for a single OS | **done** — raylib submodule source (`third_party/vendor/raylib`), `std.host`, `make check-vj-raylib-host` |
| `HOST-002` | Implement `HostInput` polling wired to that window | **done** — raylib `pollInput`/`keyDown`/`mouseX`/`mouseY`, fixture `tests/misc/testRaylibHostInput.vj` |
| `HOST-003` | Implement `HostAudio` open/queue/close | **done** — raylib `openAudio`/`queueTone`/`closeAudio`, fixture `tests/misc/testRaylibHostAudio.vj` |
| `HOST-004` | VM/native product fixture that exercises `HOST-001`–`HOST-003` | **done** — `tests/misc/testRaylibHostProduct.vj`, `make check-vj-raylib-host` |
| `HOST-005` | Package/promotion decision for host libs in releases | **done** — excluded from portable language bundle; see `vj-language-host-release-promotion-decision-2026-07-30.md` |

## Owner-selected libraries (do not drop during HOST work)

Full accepted set lives in
`docs/plan/vj-language-star-max-library-selection-2026-07-30.md`.
`HOST-*` implementation must keep this queue visible; finishing raylib does
**not** cancel libuv or CAF.

| Order | Library | Submodule | Owner work |
|---|---|---|---|
| 1 | `raysan5/raylib` | `third_party/vendor/raylib` | `HOST-001`/`002`/`003` done |
| 2 | `libuv/libuv` | `third_party/vendor/libuv` | `timer`/`poolResult`/TCP and UDP loopback done |
| 3 (now) | `actor-framework/actor-framework` (CAF) | `third_party/vendor/actor-framework` | Phase B CAF-backed `std.mailbox` done |
| optional later | `libsdl-org/SDL` | (submodule if re-opened) | second host backend only if re-opened |

All three Phase A libraries use **git submodule source builds** only.

Accepted host proposal: `docs/plan/vj-language-prop-2026-07-30-raylib-sdl-host.md`.  
`HOST-001`..`004` evidence: `make check-vj-raylib-host` (VM + native).  
`HOST-005` decision: raylib **excluded** from portable language release bundle
(`docs/plan/vj-language-host-release-promotion-decision-2026-07-30.md`;
`python3 scripts/checks/language/check_vj_host_release_promotion_decision.py`).
CAF Phase B: `make check-vj-caf-mailbox-api` (VM + native + `libcaf_core.a`).  
libuv Phase A timer remains done (`make check-vj-libuv-task-bridge`).


## Explicitly not deferred as silent debt

1. Headless game product and runtime-boundary fixtures (`031`, `032`) — **done**.
2. Host contract inventory/ownership/boundaries/syntax exclusion (`033.1`–`033.4`) — **done**.
3. hard-real-time / FPS claims — **refused**, not deferred.

## Verification

```text
python3 scripts/checks/stages/check_vj_stage_four_game_host_contracts_contract.py
```

# VJ Stage Four — Graphics / Audio / Input Host Contracts

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-033.1`–`033.4`  
**Status:** Minimum host interfaces, ownership/failure, VM/native/platform
boundaries, and core-syntax exclusion defined. Integration vs deferred record
is `033.5`.

## Owner-selected libraries (implementation must retain)

These libraries are **accepted** owner selections. Host work uses raylib first;
implementers must not drop or replace the rest of the set without a new
accepted `042` proposal.

| Track | Library | Submodule | Phase A role |
|---|---|---|---|
| Game host | `raysan5/raylib` | `third_party/vendor/raylib` | `HOST-001`..`005` done (portable bundle: excluded) |
| Async / IO | `libuv/libuv` | `third_party/vendor/libuv` | `timer`/`poolResult`/TCP and UDP loopback done |
| Actor / mailbox | `actor-framework/actor-framework` (CAF) | `third_party/vendor/actor-framework` | Phase B CAF-backed `std.mailbox` done |
| Game host (optional) | `libsdl-org/SDL` | (add submodule if reopened) | **not** Phase A |

Integration: **git submodule + source build only** (no Homebrew/system packages).  
Authoritative index:
`docs/plan/vj-language-star-max-library-selection-2026-07-30.md`.

## 033.1 Minimum host interfaces (inventory)

These are **host-owned** capabilities the Stage Four game product may need
beyond the headless fixture (`031`/`032`). None are core VJ syntax.

| Interface | Purpose | Minimum ops (sketch) |
|---|---|---|
| `HostWindow` | Present a surface | `create`, `pollEvents`, `swap`, `close` |
| `HostGfx` | Draw into the surface | `beginFrame`, `clear`, `draw`, `endFrame` |
| `HostAudio` | Output samples | `open`, `queue`, `close` |
| `HostInput` | Keyboard/mouse/gamepad | `poll`, snapshot query, `close` (if handle-shaped) |

Headless Stage Four fixtures use **synthetic input** and no window/gfx/audio.
They remain the executable product proof until a host backend ships.

## 033.2 Ownership and failure behavior

| Rule | Statement |
|---|---|
| Ownership | Host handles are owned by the caller; explicit `close` / destroy |
| Cancel | `task.cancel` does **not** close host handles (retain-not-close, `019`) |
| Fail closed | Invalid/closed handles return domain failure; never reopen silently |
| Acquire failure | Null/invalid sentinel is not closable as a live resource |
| Shutdown | Close input → audio → gfx → window (or document a different order per backend) |
| No background host threads implied | Host may use OS threads internally; VJ callables stay owner-pumped |

## 033.3 VM / native / platform boundaries

| Boundary | Rule |
|---|---|
| VM vs native | Same VJ source contract; host symbols may be native-only when the owning API says so |
| Platform | macOS/Linux/Windows backends are host packages, not language features |
| Packaging | Host libs are not implied in the portable language release bundle until promoted |
| Parity | Headless game fixtures must keep VM/native parity without host backends |

## 033.4 Engine-specific features stay outside core syntax

Forbidden as core-language additions for Stage Four:

1. ECS / scene-graph / material DSL keywords.
2. Built-in `Sprite`, `Shader`, `AudioClip` types in the language grammar.
3. Implicit render loop or vsync keywords.
4. Web/Canvas as the game identity.

Engine frameworks may exist as libraries/packages later; they must not expand
core syntax without a separate language-evolution owner task.

## Relationship to executable fixtures

| Fixture | Role |
|---|---|
| `testStageFourGameProduct.vj` | Durable headless product (`031`) |
| `testStageFourGameRuntimeBoundaries.vj` | Runtime/GC/task boundaries (`032`) |
| Host backends | **Deferred** — see `033.5` |

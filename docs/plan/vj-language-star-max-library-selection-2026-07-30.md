# VJ Library Selection (Post–Stage Five)

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Status:** Owner-selected; Phase A library tracks complete (raylib / libuv /
CAF).  
**Process:** `042` proposals accepted for the tracks below. Hard-real-time /
FPS **claims** remain refused. Phase A itself did not invent
`async`/`await`/`actor`/`channel` syntax; `async`/`await` was accepted later
under a separate proposal and is orthogonal to these host bridges.

## Integration policy (mandatory)

All owner-selected third-party libraries are integrated as **git submodules
with in-tree source builds**. Do **not** use Homebrew / system packages /
prebuilt binary drops as the product dependency path.

| Library | Submodule path |
|---|---|
| `raysan5/raylib` | `third_party/vendor/raylib` |
| `libuv/libuv` | `third_party/vendor/libuv` |
| `actor-framework/actor-framework` (CAF) | `third_party/vendor/actor-framework` |

```bash
git submodule update --init --recursive third_party/vendor/raylib \
  third_party/vendor/libuv third_party/vendor/actor-framework
```

Star counts are approximate GitHub snapshots from 2026-07-30 research.

## Owner selection (authoritative)

| Track | Selected library | Stars (approx.) | Phase A | URL |
|---|---|---:|---|---|
| Async / event / IO | `libuv/libuv` | ~27k | yes | https://github.com/libuv/libuv |
| Actor / messaging | `actor-framework/actor-framework` (CAF) | ~3.4k | yes (after mailbox API) | https://github.com/actor-framework/actor-framework |
| Game host (primary) | `raysan5/raylib` | ~34k | **yes — first** | https://github.com/raysan5/raylib |
| Game host (optional) | `libsdl-org/SDL` | ~16k | **no** (deferred second backend) | https://github.com/libsdl-org/SDL |

**Host decision (2026-07-30):** Phase A implements `HOST-001`/`002` on
**raylib only**, from the raylib submodule sources (`HOST-002` verified).
Optional `HOST-003` audio may trail. SDL remains a documented optional second
backend; if reopened, it must also arrive as a git submodule + source build.

**Retention rule:** While implementing `HOST-*`, keep **raylib + libuv + CAF**
as the accepted Phase A library set. Host progress must not erase or replace
libuv/CAF; those tracks remain queued after host Phase A.

## Explicit non-goals (unchanged)

1. Phase A library bridges alone do not invent `async` / `await` / `channel` /
   `actor` **syntax**. Syntax requires a separate accepted `042` proposal.
2. No hard-real-time GC or portable FPS **guarantees**.
3. Folly / NoahGameFrame are **not** selected for these tracks.
4. Dual host backends are **not** Phase A scope.
5. System-package (Homebrew/apt) linkage is **not** an accepted integration path
   for these three libraries.

## Syntax ownership after library Phase A (owner-clarified)

Once `async`/`await` syntax is accepted
(`VJLANG-PROP-2026-07-31-async-await`), its **product target is Node.js-like
suspend/resume**, and completion is owned by the **libuv** track — not by
CAF and not by raylib. CAF remains mailbox/actor; raylib remains game host.
See `docs/plan/vj-language-async-await-contract-2026-07-31.md` §0.

## Accepted proposals

| Proposal id | Track | Status | Doc |
|---|---|---|---|
| `VJLANG-PROP-2026-07-30-raylib-sdl-host` | Host (raylib primary) | **accepted** | `vj-language-prop-2026-07-30-raylib-sdl-host.md` |
| `VJLANG-PROP-2026-07-30-libuv-async-bridge` | Async | **accepted** | `vj-language-prop-2026-07-30-libuv-async-bridge.md` |
| `VJLANG-PROP-2026-07-30-caf-actor-mailbox` | Actor | **accepted** | `vj-language-prop-2026-07-30-caf-actor-mailbox.md` |

## Recommended execution order

1. **raylib** host from submodule: `HOST-001`..`005` done (portable bundle
   excludes `libvj_raylib.a`; see host release promotion decision).
2. **libuv** submodule bridge under `std.task`: `timer` + `poolResult` +
   TCP/UDP loopback done (`make check-vj-libuv-task-bridge`).
3. **CAF** submodule mailbox/actor bridge: Phase A API + Phase B CAF-backed
   `std.mailbox` done (`make check-vj-caf-mailbox-api`).
4. SDL second backend only if a later owner task requires it (submodule + source).

## Verification (selection doc only)

```text
test -f docs/plan/vj-language-star-max-library-selection-2026-07-30.md
test -f third_party/vendor/raylib/src/raylib.h
test -f third_party/vendor/libuv/include/uv.h
test -d third_party/vendor/actor-framework/libcaf_core
test -f docs/plan/vj-language-prop-2026-07-30-libuv-async-bridge.md
test -f docs/plan/vj-language-prop-2026-07-30-caf-actor-mailbox.md
test -f docs/plan/vj-language-prop-2026-07-30-raylib-sdl-host.md
```

# VJ Stage Four — HOST-005 Host Library Release Promotion Decision

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `HOST-005` / `VJLANG-LT-033.5`  
**Status:** **decided** (finite; no portable-bundle promotion in this turn)

## Decision

**Do not promote** raylib / game-host archives into the portable VJ Language
Platform release bundle on the current Stage 9 / `RLS` line.

| Artifact | Portable language release bundle | Developer `zig build` / repo gates |
|---|---|---|
| `libvj_raylib.a` | **Excluded** until a later release-owner promotion task | **Included** under `$VJ_ARTIFACT_ROOT/lib/` for `HOST-001`..`004` and native host emit |
| GLFW / OpenGL / audio OS frameworks | Not implied by language release | Linked only when native host products resolve `libvj_raylib.a` |

This matches the Stage Four host contract packaging rule: host libs are not
implied in the portable language release until explicitly promoted
(`docs/plan/vj-language-stage-four-game-host-contracts-2026-07-30.md` §033.3).

## Related (not host packages; recorded for release clarity)

These are language-foundation native companions, not `HOST-*` packages:

| Artifact | Role | Bundle note |
|---|---|---|
| `libvj_libuv.a` | `std.task.timer` native | Must travel with any release stage that claims native timer emit |
| `libcaf_core.a` | `std.mailbox` native (CAF) | Must travel with any release stage that claims native mailbox emit |
| `libvj_native_link.a` | Native runtime bundle | Already a release/native-link surface; does not by itself promote raylib |

Promoting libuv/CAF archives is a **language-runtime native-link** decision for
the release owner (`RLS`), not `HOST-005`. `HOST-005` only freezes the host
(raylib) exclusion.

## Promotion criteria (future owner task)

A later release-owner task may flip `libvj_raylib.a` to **included** only when
all of the following exist:

1. Explicit `RLS` / `VERSION-NOTES.md` inclusion line naming `libvj_raylib.a`
2. Per-target size, signing, and clean-host evidence for macOS/Linux (Windows if claimed)
3. Documented framework/shared-lib closure for GLFW/OpenGL/audio on each target
4. No FPS / hard-real-time claim attached to the promotion

Until then, public install docs must treat game-host graphics/audio as
**developer/source builds** (`make check-vj-raylib-host`), not as a portable
bundle feature.

## Forbidden claims

1. “Portable VJ release includes raylib / game host” — **false** under this decision
2. FPS / hard-real-time guarantees — still **refused**
3. Homebrew / system raylib packages — still **forbidden** (submodule source only)

## Verification

```text
python3 scripts/checks/language/check_vj_host_release_promotion_decision.py
make check-vj-raylib-host
```

## Closes

- `HOST-005` in `docs/plan/vj-language-stage-four-game-host-deferred-record-2026-07-30.md`

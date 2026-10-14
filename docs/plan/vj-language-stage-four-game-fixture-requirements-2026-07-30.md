# VJ Stage Four — Game-Loop Product Fixture Requirements

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-031.1`  
**Status:** Requirements locked for the durable Stage Four game product.
Implementation `031.2`; background load/cancel `031.3`; state/cleanup verify
`031.4`; regression preservation `031.5`.

## Purpose

Define the **smallest complete** durable game-loop product that exercises frame
update, synthetic input, state, background resource loading, and exit using
shipped `std.task` (and optional config/fs compose). Graphics/audio/input host
APIs remain later (`033`); this fixture stays headless and deterministic.

Foundation `tests/misc/testGameProductFixture.vj` remains a Stage Three/foundation
smoke. Stage Four owns a **separate durable fixture**.

## Required behaviors (`031.2`+)

| Area | Requirement |
|---|---|
| Frame update | Fixed number of discrete frames; deterministic score evolution |
| Input | Synthetic per-frame input value (no OS event loop / windowing) |
| State | Mutable game state object updated each frame after resource ready |
| Resource | Background `task.spawn` load joins across frames via `waitFor(..., 0)` + `pump` |
| Cancel | Unused background load cancelled and still closed at exit |
| Exit | Close all task handles; exit `0`; print machine-checkable line |

## Non-goals

1. Real graphics, audio, or input device integration (`033`).
2. hard-real-time frame budgets or FPS claims (`027.3` / `026.5`).
3. Engine-specific ECS or scene-graph syntax in core language.

## Proposed identity

| Item | Path |
|---|---|
| Fixture | `tests/misc/testStageFourGameProduct.vj` |
| Gate | `scripts/checks/stages/check_vj_stage_four_game_product_vm_native.sh` |
| Makefile | `make check-vj-stage-four-game` |

## Verification

```text
python3 scripts/checks/stages/check_vj_stage_four_game_fixture_requirements_contract.py
```

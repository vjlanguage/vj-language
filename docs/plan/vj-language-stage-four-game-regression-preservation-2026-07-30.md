# VJ Stage Four — Game Long-Term Regression Preservation

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-031.5`  
**Status:** Durable game product fixture preserved as a long-term regression
owner. Completes `VJLANG-LT-031`.

## Canonical identity

| Role | Path |
|---|---|
| Fixture | `tests/misc/testStageFourGameProduct.vj` |
| Requirements | `docs/plan/vj-language-stage-four-game-fixture-requirements-2026-07-30.md` |
| Gate | `scripts/checks/stages/check_vj_stage_four_game_product_vm_native.sh` |
| Makefile | `make check-vj-stage-four-game` |

## Preservation rules

1. Do not delete/rename the fixture without updating this owner and Makefile.
2. Keep foundation `testGameProductFixture.vj` separate.
3. Later `032`/`033` may extend evidence; they must not silently replace this identity.

## Forbidden

1. Turning this into a graphics/engine claim.
2. FPS or hard-real-time claims from a green gate.

## Verification

```text
make check-vj-stage-four-game
python3 scripts/checks/stages/check_vj_stage_four_game_regression_contract.py
```

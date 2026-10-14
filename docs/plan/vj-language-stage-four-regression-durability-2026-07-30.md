# VJ Stage Four — Regression Durability

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-037.3`  
**Status:** Server, game, and tool Stage Four fixtures remain durable
long-term regression programs.

## Durable fixtures

| Product | Fixture | Preservation / gate |
|---|---|---|
| Server | `tests/misc/testStageFourServerProduct.vj` | `check_vj_stage_four_server_regression_contract.py` |
| Game | `tests/misc/testStageFourGameProduct.vj` | `check_vj_stage_four_game_regression_contract.py` |
| Tool | `tests/misc/testStageFourToolProduct.vj` | `check_vj_stage_four_tool_regression_contract.py` |

Supporting CLI/runtime fixtures remain secondary and must not replace the
Stage Four product identities above.

## Forbidden

1. Deleting a Stage Four fixture without a replacement owner task.
2. Softening observable lines to silence failures.
3. Collapsing three products into one opaque smoke script without per-product
   evidence.

## Verification

```text
python3 scripts/checks/stages/check_vj_stage_four_regression_durability_contract.py
```

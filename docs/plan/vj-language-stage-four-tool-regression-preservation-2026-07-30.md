# VJ Stage Four — Tool Fixture Regression Preservation

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-034.5`  
**Status:** Stage Four tool product identity locked for long-term regression.

## Durable identity

| Item | Path |
|---|---|
| Stage Four fixture | `tests/misc/testStageFourToolProduct.vj` |
| Gate | `scripts/checks/stages/check_vj_stage_four_tool_product_vm_native.sh` |
| Makefile | `make check-vj-stage-four-tool` |
| Foundation smoke (supporting) | `tests/misc/testToolProductFixture.vj` |
| CLI contract (supporting) | `tests/misc/testCliCompilerToolFixture.vj` |

## Preservation rules

1. Keep the Stage Four fixture as the product regression for scan / diagnostic /
   parallel / cancel / progress / logging / exit.
2. Do not replace Stage Four identity with foundation smoke alone.
3. Observable line must remain:
   `STAGE4_TOOL completed=3 failed=1 cancelled=1 diags=1 exit=1`
4. VM and native must agree on exit code and observable line.

## Forbidden

1. Deleting the Stage Four fixture without a replacement owner task.
2. Softening failure diagnostics into silent success.
3. Claiming public `std.args` or a second parser API from this fixture.

## Verification

```text
make check-vj-stage-four-tool
python3 scripts/checks/stages/check_vj_stage_four_tool_regression_contract.py
```

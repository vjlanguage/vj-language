# VJ Stage Four — Game Product Fixture Implementation

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-031.2`–`031.4`  
**Status:** Minimal deterministic loop with background load/cancel and cleanup
implemented. Regression preservation is `031.5`.

## Deliverable

`tests/misc/testStageFourGameProduct.vj`

| Subtask | Coverage |
|---|---|
| `031.2` | 3-frame deterministic loop; synthetic `readInput`; score evolution |
| `031.3` | Background `loadLevel` + cancelled unused load + `pump` |
| `031.4` | `score==18`, `inputSum==6`, retained resource, both handles closed |

Observable:

```text
STAGE4_GAME frames=3 score=18 cancelled=1 resourceReady=1 exit=0
```

## Verification

```text
./scripts/checks/stages/check_vj_stage_four_game_product_vm_native.sh
```

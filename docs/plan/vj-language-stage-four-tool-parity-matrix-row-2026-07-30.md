# VJ Stage Four — Tool Parity Matrix Row

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-036.4`  
**Status:** Stage Four tool product row preserved for long-term VM/native
parity inventory.

## Matrix row

| Capability | Executable evidence | Status |
|---|---|---|
| Stage Four tool scan / cancel / diagnostic / exit | `testStageFourToolProduct.vj` via `make check-vj-stage-four-tool-acceptance` | VM/native pass |
| Stage Four tool CLI failure matrix | `testStageFourToolCli.vj` via `make check-vj-stage-four-tool-cli` | VM/native pass |

The foundation matrix document
`docs/plan/vj-language-vm-native-parity-matrix-2026-07-29.md` indexes this row
under Stage Four product validation. The executable gates remain the Stage Four
tool Makefile targets; they are not folded into the historical Stage One matrix
runner without an owner task.

## Verification

```text
python3 scripts/checks/stages/check_vj_stage_four_tool_parity_matrix_row.py
make check-vj-stage-four-tool-acceptance
```

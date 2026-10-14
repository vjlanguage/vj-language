# VJ Stage Four — Tool VM/Native Compare

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-036.1`  
**Status:** Product and CLI tool fixtures compared on VM vs native for
observables, diagnostics markers, exit codes, and work-tree cleanup.

## Compared surfaces

| Fixture | Observable | Exit |
|---|---|---|
| `testStageFourToolProduct.vj` | `STAGE4_TOOL completed=3 failed=1 cancelled=1 diags=1 exit=1` | `0` (fixture asserts; product exit encoded in line) |
| `testStageFourToolCli.vj` | `STAGE4_TOOL_CLI usage=ok config=ok partial=1/2 diags=3 exit=1` | `0` |

## Forbidden

1. Accepting stdout drift between VM and native.
2. Softening typed `TOOL-IO-001` / CLI diagnostic kinds.
3. Claiming portable release staging from this compare (`039`).

## Verification

```text
./scripts/checks/stages/check_vj_stage_four_tool_vm_native_compare.sh
```

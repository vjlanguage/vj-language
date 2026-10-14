# VJ Stage Four — Tool Clean-Environment and Relocation Checks

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-036.3`  
**Status:** Native binary for the Stage Four tool product runs under
`env -i` / `PATH=/nonexistent` after a tree-local build; relocation of a release
stage is explicitly deferred to release lanes when a stage root is unavailable.

## Checks

| Check | Action |
|---|---|
| VM/native correctness | `check_vj_stage_four_tool_product_vm_native.sh` + CLI gate |
| Native clean env | Build `stage4-tool` exe from `testStageFourToolProduct.vj`, run with `/usr/bin/env -i` and `PATH=/nonexistent` |
| Relocation | Recorded deferred unless `VJ_RELEASE_STAGE_ROOT` is set; then relocate/build/run the same fixture |

## Forbidden

1. Treating clean-env success as a portable release bundle claim (`039`).
2. Inventing a fake release stage to force relocation green.

## Verification

```text
./scripts/checks/stages/check_vj_stage_four_tool_clean_env.sh
```

Owner: `VJLANG-LT-036.3`. Uses `env -i` and `PATH=/nonexistent`.
Fixture: `testStageFourToolProduct.vj`.

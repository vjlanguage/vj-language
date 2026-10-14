# VJ Stage Four — Server VM/Native and Clean-Environment Checks

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-028.4`  
**Status:** VM/native correctness and native clean-environment execution verified
for `testStageFourServerProduct.vj` (includes `028.3` failure paths). Long-term
regression preservation remains `028.5`.

## Checks

| Check | Command / action |
|---|---|
| VM + native correctness | `scripts/checks/stages/check_vj_stage_four_server_product_vm_native.sh` |
| Native clean env | Build exe under the tree, then run with `/usr/bin/env -i` and `PATH=/nonexistent` (no developer PATH, no `VJ_ZIG`, empty `HOME`/`VJ_CACHE`) |

## Entry point

```text
./scripts/checks/stages/check_vj_stage_four_server_clean_env.sh
```

## Forbidden

1. Treating clean-env success as a portable release bundle claim (`039` / release lanes).
2. Skipping VM/native correctness before the clean run.
3. Relying on checkout-relative inputs at **execution** time of the native binary.

## Verification

Observed: `./scripts/checks/stages/check_vj_stage_four_server_clean_env.sh` passes on the
development host.

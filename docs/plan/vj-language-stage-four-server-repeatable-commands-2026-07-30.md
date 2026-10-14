# VJ Stage Four — Server Repeatable Build and Run Commands

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-029.4`  
**Status:** Repeatable commands published for Stage Four server VM/native
acceptance. Completes `VJLANG-LT-029`.

## Commands

| Purpose | Command |
|---|---|
| Observables contract | `python3 scripts/checks/stages/check_vj_stage_four_server_observables_contract.py` |
| VM/native compare | `./scripts/checks/stages/check_vj_stage_four_server_vm_native_compare.sh` |
| Module/package/FFI/resource | `./scripts/checks/stages/check_vj_stage_four_server_module_package_ffi_resource.sh` |
| Clean-env + correctness | `make check-vj-stage-four-server` |
| Aggregate acceptance | `./scripts/checks/stages/check_vj_stage_four_server_acceptance.sh` |

Direct fixture:

```text
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testStageFourServerProduct.vj
$VJ_ARTIFACT_ROOT/bin/vj build tests/misc/testStageFourServerProduct.vj --emit exe -o /tmp/vj-stage4-server
/tmp/vj-stage4-server
```

## Forbidden

1. Ad-hoc one-off shell without updating this owner when the entrypoints change.
2. Substituting Express/HTTP demos for these commands.

## Verification

```text
./scripts/checks/stages/check_vj_stage_four_server_acceptance.sh
```

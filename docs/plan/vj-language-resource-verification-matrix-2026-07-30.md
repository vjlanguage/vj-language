# VJ Resource-Handle Verification Matrix

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-019.5`  
**Status:** Matrix defined and gated on top of `VJLANG-LT-019.1`–
`VJLANG-LT-019.4`. Domain owners (`011`–`014`, task, collections) remain
authoritative for deeper suites; this task aggregates one cross-type proof lane.

## Scope

Verify every shipped handle class from the resource inventory through:
1. the 019 contract checkers (inventory, defer, GC/abandoned, diagnostics);
2. one focused VM + native (or VM-destroy) evidence path per class.

## Matrix

| Class | Surfaces | Contract anchors | Focused runtime gate |
|---|---|---|---|
| Path-scoped | `std.fs` whole-file ops | `019.1` inventory; `011.x` fs | `scripts/checks/language/check_vj_fs_resources_vm_native.sh` |
| Opaque network | socket listener/conn/UDP | `013.x`; `019.2`–`019.4` | `scripts/checks/language/check_vj_socket_loopback_failure_vm_native.sh` |
| Opaque process | `std.process` | `012.x`; `019.2`–`019.4` | `scripts/checks/language/check_vj_process_matrix_vm_native.sh` |
| Opaque task | `std.task` close/abandon | task ownership; `019.3`–`019.4` | `scripts/checks/workflow/check_vj_task_close_matrix.sh` |
| Integer DB | connect/`close`/`resultFree` | `014.2`/`014.5`; `019.3`–`019.4` | Aggregate runs `tests/misc/testDbCloseAbandoned.vj` VM+native plus `scripts/checks/language/check_vj_database_abandoned_cleanup_contract.py`; full `check_vj_db_close_abandoned_vm_native.sh` (includes `test-vm`) remains `014.5` |
| Integer collections | typed map/set `*Free` | `018.x`; `019.2`/`019.4` | `scripts/checks/language/check_vj_typed_collections_lookup_vm_native.sh` |

Cross-cutting contracts (required every run):

- `scripts/checks/language/check_vj_resource_handle_inventory.py`
- `scripts/checks/language/check_vj_resource_ownership_defer_contract.py`
- `scripts/checks/language/check_vj_resource_gc_abandoned_cleanup_contract.py`
- `scripts/checks/language/check_vj_resource_invalid_use_diagnostics_contract.py`

Aggregate lane: `scripts/checks/language/check_vj_resource_types_vm_native.sh`.

## Coverage claims (honest)

1. **Path-scoped fs** — no public open handle; resources prove in-call open/close
   and fail-closed path errors, not `defer close` of a returned fd.
2. **Opaque handles** — acquire → use → `close` (and failure/null paths where
   the domain gate includes them). Double-close idempotence is owned by domain
   contracts; this matrix does not re-prove every negative code.
3. **DB** — explicit close/`resultFree` plus abandoned cleanup contract; the
   `test-vm` destroy case remains evidence under `VJLANG-LT-014.5` when the
   full db abandoned script is run.
4. **Collections** — lookup/`*Free` VM+native path; product/negative breadth
   remains `VJLANG-LT-018.5`.
5. **Not claimed** — public `std.fs` file handles, `std.log` sinks, or a unified
   `Resource` type.

## Rejected alternatives

1. Marking 019.5 complete from contract docs alone with no runtime gates.
2. Substituting Express/HTTP product apps for foundation handle classes.
3. Claiming public file-handle coverage that the inventory marks absent.

## Relationship to adjacent owners

- Inventory / defer / GC / diagnostics: `VJLANG-LT-019.1`–`019.4`
- Domain suites: `011`–`014`, task close, `018.5`

## Verification

`scripts/checks/language/check_vj_resource_verification_matrix_contract.py` checks this matrix
document. `scripts/checks/language/check_vj_resource_types_vm_native.sh` runs the aggregate lane.

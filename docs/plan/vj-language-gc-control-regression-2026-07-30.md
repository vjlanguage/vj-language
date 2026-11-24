# VJ GC Control Regression Coverage

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-024.5`  
**Status:** Regression mapping for each product-supported GC control from
`024.1`–`024.4`.

## Scope

Add and machine-check regression evidence for every control marked appropriate
for at least one of server / game / tool. Semantics stay in `024.1`–`024.3`;
profile selection stays in `024.4`. Diagnostics stay in `023.*`.

Hard-real-time refusal: `FOUNDATION-012`.

## Active control ABI under test

Product controls are the mark-sweep C API in `include/vj/gc.hpp` /
`src/runtime/gc.cpp`. The VM object mark-sweep (`vj_vm_collect_garbage`) is a
**separate** heap path and does not currently share incremental budgets or
`max_heap_size` knobs with `GC*`.

Therefore this task does **not** invent `std.gc` control setters that would
pretend the VM/native mutator path honors `gc.h` incremental or heap-ceiling
controls. That would be a shim. Public `stdlib/std/gc.vj` remains
diagnostic-only until a later finite owner task unifies the control ABI across
embedder `GC*`, VM object GC, and native.

## Supported-control → regression map

| Control | Profile use | Primary regression | Also covered by |
|---|---|---|---|
| Automatic pressure `gc_maybe_collect` | Default all | `test_gc_maybe_collect` | `test_gc_control_product_matrix`, `test_gc_incremental_with_maybe_collect` |
| Manual STW `gc_collect` | Boundary OK | `test_gc_collect_unreachable` | `test_gc_collect_preserves_rooted`, `test_gc_control_product_matrix` |
| Finish cycle `gc_finish_cycle` | Sync points | `test_gc_start_incremental` | `test_gc_control_product_matrix` |
| Incremental enable + step/time budgets | Prefer server/game | `test_gc_incremental_config`, `test_gc_step_timed` | `test_gc_incremental_step`, `test_gc_control_product_matrix` |
| Heap ceiling `max_heap_size` fail-null | Isolation / batch | `test_gc_heap_limit` | `test_gc_control_product_matrix` |
| Process RSS `vj_memory_set_limit` | Host/ops only | Contract separation in `024.2` checker | Not a `gc.h` control; no `std.gc` API |
| Background / concurrent GC | Forbidden all | Absence gate in `024.3` checker | Must not gain `gc_start_background*` |
| Diagnostics / export | Prefer all | `023.*` VM/native gates | Out of control-setter scope |

Consolidated smoke: `test_gc_control_product_matrix` in
`tests/runtime/test_gc.cpp` exercises manual collect, maybe_collect,
incremental+finish, and heap fail-null in one LT-024.5 owner test.

## Public VJ surface outcome

| Surface | Status after `024.5` |
|---|---|
| `std.gc` diagnostics | Supported (`023`) |
| `std.gc` control setters | **Not shipped** (no shim across VM/native ≠ `GC*` ABI) |
| Embedder `gc.h` controls | Supported; regression-covered by `scripts/maintenance/vj_build.sh test-doctest-gc` |

A future owner task may add honest `std.gc` controls only after the product
execution paths share the configured knobs.

## Forbidden claims

1. Claiming `std.gc.collect` / incremental / heap APIs exist when they do not.
2. Treating VM `vj_vm_collect_garbage` as full regression for `gc.h`
   incremental budgets or `max_heap_size`.
3. Using RSS kill tests as GC heap-ceiling evidence.
4. Marking background GC as tested-supported.

## Verification

```text
python3 scripts/checks/language/check_vj_gc_control_regression_contract.py
scripts/maintenance/vj_build.sh test-doctest-gc
```

The checker verifies this map against `tests/runtime/test_gc.cpp`, keeps
`stdlib/std/gc.vj` diagnostic-only, and requires the consolidated matrix test.

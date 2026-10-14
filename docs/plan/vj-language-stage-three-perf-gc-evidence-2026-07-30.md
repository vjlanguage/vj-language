# VJ Stage Three — Performance and GC Evidence Verification

<!-- VJ-DOC-SCOPE: historical; reviewed 2026-10-02 -->
> **Applicability:** Historical reference. The retained body describes an earlier implementation, proposal, or retired queue; its present-tense priorities and capability claims are not current guidance. Do not execute its queues or treat its examples as current acceptance.
> Use the [accepted product direction](../design/vj-agent-first-direction-2026-10-02.md) and [current source-state reference](../design/vj-current-state-2026-10-02.md) for current entry points.

**Date:** 2026-07-30  
**Owner task:** `VJLANG-LT-027.1`  
**Status:** Stage Three performance and GC evidence from `022`–`026` is
re-verified as a single acceptance lane. Observability reference, claim
boundary statement, measured product fixtures, and the reviewable change
record remain `027.2`–`027.5`.

## Scope

Confirm that every completed Stage Three owner (`VJLANG-LT-022` … `026`) still
has executable evidence:

| Bucket | Evidence surface |
|---|---|
| `022` | Product perf environment + recorded VM/native results |
| `023` | GC observability inventory, diagnostic ABI, export, overhead |
| `024` | GC control budgets, limits, background policy, profiles, regressions |
| `025` | Retention audits, release fixtures, finalizer/pin/barrier/roots, OWN-* |
| `026` | Metrics, baseline, variation, CI/local gate, claim wall |

Does **not** publish the observability reference (`027.2`), restate the
GC-default boundary (`027.3`), re-measure live product fixtures (`027.4`), or
write the Stage Three acceptance record (`027.5`).

## Entry point

```text
python3 scripts/checks/stages/check_vj_stage_three_perf_gc_evidence.py
```

Optional (heavier; enabled by default when `zig` is on PATH):

```text
python3 scripts/checks/stages/check_vj_stage_three_perf_gc_evidence.py --with-test-gc
```

Skip C++ GC suite:

```text
python3 scripts/checks/stages/check_vj_stage_three_perf_gc_evidence.py --no-test-gc
```

## Checker inventory (must stay green)

### Performance (`022`, `026`)

- `scripts/checks/language/check_vj_product_perf_environment_contract.py`
- `scripts/checks/language/check_vj_product_perf_results_contract.py`
- `scripts/checks/language/check_vj_perf_regression_metrics_contract.py`
- `scripts/checks/language/check_vj_perf_baseline_storage_contract.py`
- `scripts/checks/language/check_vj_perf_variation_policy_contract.py`
- `scripts/checks/language/check_vj_perf_claim_wall_contract.py`
- `scripts/checks/language/check_vj_perf_regression_gate.py`

### GC observability (`023`)

- `scripts/checks/language/check_vj_gc_observability_inventory.py`
- `scripts/checks/language/check_vj_gc_diagnostic_vs_internal_contract.py`
- `scripts/checks/language/check_vj_gc_diagnostics_vm_native.sh`
- `scripts/checks/language/check_vj_gc_export_report_vm_native.sh`
- `scripts/checks/language/check_vj_gc_overhead_failure_vm_native.sh`

### GC controls (`024`)

- `scripts/checks/language/check_vj_gc_control_budgets_manual_contract.py`
- `scripts/checks/language/check_vj_gc_memory_limits_failure_contract.py`
- `scripts/checks/language/check_vj_gc_background_collection_contract.py`
- `scripts/checks/language/check_vj_gc_control_product_profiles_contract.py`
- `scripts/checks/language/check_vj_gc_control_regression_contract.py`

### Retention / ownership (`025`)

- `scripts/checks/language/check_vj_long_lived_retention_audit_contract.py`
- `scripts/checks/workflow/check_vj_task_execution_retention_audit_contract.py`
- `scripts/checks/language/check_vj_retention_release_fixtures_vm_native.sh`
- `scripts/checks/language/check_vj_gc_finalizer_pin_barrier_roots_contract.py`
- `scripts/checks/language/check_vj_ownership_unresolved_tasks_contract.py`

### Runtime suite

- `zig build test-gc` (default when available)

## Forbidden

1. Marking `027.1` complete while any inventory checker fails.
2. Treating a green `027.1` lane as hard-real-time or portability proof (`026.5`).
3. Skipping ownership of deferred `OWN-*` rows; they must remain registered.

## Verification

Observed: run `scripts/checks/stages/check_vj_stage_three_perf_gc_evidence.py` and record
pass counts in the Stage Three acceptance record (`027.5`).

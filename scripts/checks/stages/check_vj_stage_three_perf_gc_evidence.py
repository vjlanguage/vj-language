#!/usr/bin/env python3
"""LT-027.1: verify Stage Three performance and GC evidence (022–026)."""

from __future__ import annotations

import argparse
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-stage-three-perf-gc-evidence-2026-07-30.md"

PYTHON_CHECKS = (
    # 022
    "scripts/checks/language/check_vj_product_perf_environment_contract.py",
    "scripts/checks/language/check_vj_product_perf_results_contract.py",
    # 026 (gate re-runs 026.1–026.3 + 026.5; listed leaf checkers first for clarity)
    "scripts/checks/language/check_vj_perf_regression_metrics_contract.py",
    "scripts/checks/language/check_vj_perf_baseline_storage_contract.py",
    "scripts/checks/language/check_vj_perf_variation_policy_contract.py",
    "scripts/checks/language/check_vj_perf_claim_wall_contract.py",
    "scripts/checks/language/check_vj_perf_regression_gate.py",
    # 023
    "scripts/checks/language/check_vj_gc_observability_inventory.py",
    "scripts/checks/language/check_vj_gc_diagnostic_vs_internal_contract.py",
    # 024
    "scripts/checks/language/check_vj_gc_control_budgets_manual_contract.py",
    "scripts/checks/language/check_vj_gc_memory_limits_failure_contract.py",
    "scripts/checks/language/check_vj_gc_background_collection_contract.py",
    "scripts/checks/language/check_vj_gc_control_product_profiles_contract.py",
    "scripts/checks/language/check_vj_gc_control_regression_contract.py",
    # 025
    "scripts/checks/language/check_vj_long_lived_retention_audit_contract.py",
    "scripts/checks/workflow/check_vj_task_execution_retention_audit_contract.py",
    "scripts/checks/language/check_vj_gc_finalizer_pin_barrier_roots_contract.py",
    "scripts/checks/language/check_vj_ownership_unresolved_tasks_contract.py",
)

SHELL_CHECKS = (
    "scripts/checks/language/check_vj_gc_diagnostics_vm_native.sh",
    "scripts/checks/language/check_vj_gc_export_report_vm_native.sh",
    "scripts/checks/language/check_vj_gc_overhead_failure_vm_native.sh",
    "scripts/checks/language/check_vj_retention_release_fixtures_vm_native.sh",
)


def run(cmd: list[str], label: str) -> int:
    print(f"=== Stage Three evidence: {label} ===")
    if cmd[:2] == ["zig", "build"]:
        cmd = [str(ROOT / "scripts/maintenance/vj_build.sh"), *cmd[2:]]
    return subprocess.run(cmd, cwd=str(ROOT)).returncode


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--no-test-gc",
        action="store_true",
        help="Skip zig build test-gc",
    )
    parser.add_argument(
        "--with-test-gc",
        action="store_true",
        help="Force zig build test-gc (default when zig is available)",
    )
    args = parser.parse_args()

    errors: list[str] = []
    if not CONTRACT.is_file():
        errors.append("missing 027.1 evidence contract")
    else:
        text = CONTRACT.read_text(encoding="utf-8")
        for phrase in (
            "VJLANG-LT-027.1",
            "022",
            "023",
            "024",
            "025",
            "026",
            "027.2",
            "026.5",
            "check_vj_stage_three_perf_gc_evidence.py",
            "zig build test-gc",
            "Forbidden",
        ):
            if phrase not in text:
                errors.append(f"027.1 contract missing: {phrase}")

    for rel in PYTHON_CHECKS + SHELL_CHECKS:
        if not (ROOT / rel).is_file():
            errors.append(f"missing checker: {rel}")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    failures: list[str] = []
    for rel in PYTHON_CHECKS:
        if run([sys.executable, str(ROOT / rel)], rel) != 0:
            failures.append(rel)

    for rel in SHELL_CHECKS:
        if run(["bash", str(ROOT / rel)], rel) != 0:
            failures.append(rel)

    want_gc = (not args.no_test_gc) and (
        args.with_test_gc or shutil.which("zig") is not None
    )
    if want_gc:
        if run(["zig", "build", "test-gc"], "zig build test-gc") != 0:
            failures.append("zig build test-gc")
    elif args.no_test_gc:
        print("SKIP zig build test-gc (--no-test-gc)")
    else:
        print("SKIP zig build test-gc (zig not on PATH)")

    total = len(PYTHON_CHECKS) + len(SHELL_CHECKS) + (1 if want_gc else 0)
    passed = total - len(failures)
    if failures:
        print("ERROR: Stage Three perf/GC evidence lane failed:")
        for failure in failures:
            print(f"  - {failure}")
        print(f"VJ Stage Three perf/GC evidence: {passed}/{total} failed")
        return 1

    print(f"VJ Stage Three perf/GC evidence: {passed}/{total} checks passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())

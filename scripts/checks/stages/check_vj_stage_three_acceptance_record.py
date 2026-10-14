#!/usr/bin/env python3
"""Check LT-027.5 Stage Three independently reviewable acceptance record."""

from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[3]
RECORD = ROOT / "docs/completed/vj-language-stage-three-acceptance-2026-07-30.md"

REQUIRED_COMMANDS = (
    "scripts/checks/stages/check_vj_stage_three_perf_gc_evidence.py",
    "scripts/checks/language/check_vj_runtime_observability_reference_contract.py",
    "scripts/checks/language/check_vj_gc_default_non_hard_realtime_boundary_contract.py",
    "scripts/checks/stages/check_vj_stage_three_product_fixtures_measured.sh",
)


def main() -> int:
    errors: list[str] = []
    if not RECORD.is_file():
        print("ERROR: missing Stage Three acceptance record")
        return 1

    text = RECORD.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-027.5",
        "VJLANG-LT-022",
        "VJLANG-LT-027",
        "Stage Three is accepted",
        "check_vj_stage_three_perf_gc_evidence.py",
        "check_vj_runtime_observability_reference_contract.py",
        "check_vj_gc_default_non_hard_realtime_boundary_contract.py",
        "check_vj_stage_three_product_fixtures_measured.sh",
        "check-vj-product-perf-gate",
        "vj-runtime-observability.md",
        "Non-claims",
        "hard-real-time",
        "OWN-001",
        "23/23",
        "mark-sweep",
        "Stage exit goal check",
    )
    for phrase in required:
        if phrase not in text:
            errors.append(f"acceptance record missing: {phrase}")

    for rel in REQUIRED_COMMANDS:
        if not (ROOT / rel).is_file():
            errors.append(f"missing evidence command script: {rel}")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    # Re-run lightweight Stage Three doc contracts (not the full measured lane).
    light = (
        "scripts/checks/language/check_vj_runtime_observability_reference_contract.py",
        "scripts/checks/language/check_vj_gc_default_non_hard_realtime_boundary_contract.py",
        "scripts/checks/language/check_vj_perf_claim_wall_contract.py",
    )
    for rel in light:
        print(f"=== Stage Three acceptance recheck: {rel} ===")
        rc = subprocess.run([sys.executable, str(ROOT / rel)], cwd=str(ROOT)).returncode
        if rc != 0:
            print(f"ERROR: recheck failed: {rel}")
            return rc

    print("VJ Stage Three acceptance: reviewable change record present")
    print("VJ Stage Three acceptance: evidence commands and non-claims recorded")
    return 0


if __name__ == "__main__":
    sys.exit(main())

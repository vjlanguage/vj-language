#!/usr/bin/env python3
"""Check the bounded LT-021.5 Stage Two independently reviewable change record."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
RECORD = ROOT / "docs/completed/vj-language-stage-two-acceptance-2026-07-30.md"
MATRIX = ROOT / "docs/plan/vj-language-stage-two-coverage-deferred-matrix-2026-07-30.md"


def main() -> int:
    text = RECORD.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-021.5",
        "VJLANG-LT-011",
        "VJLANG-LT-021",
        "Stage Two is accepted",
        "check_vj_stage_two_stdlib_contracts.py",
        "check_vj_stage_two_product_users_vm_native.sh",
        "check_vj_stage_two_tooling_parity.sh",
        "check_vj_stage_two_coverage_deferred_matrix_contract.py",
        "43/43",
        "language-reference.md",
        "Deferred scope",
        "std.log",
        "std.args",
        "async",
        "no private duplicate libraries",
        "Stage exit goal check",
    )
    missing = [phrase for phrase in required if phrase not in text]
    errors = [f"record missing: {phrase}" for phrase in missing]

    if not MATRIX.is_file():
        errors.append("021.4 coverage matrix missing")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ Stage Two acceptance: reviewable change record present")
    print("VJ Stage Two acceptance: evidence commands and deferred scope recorded")
    print("VJ Stage Two acceptance: exit-goal check recorded")
    return 0


if __name__ == "__main__":
    sys.exit(main())

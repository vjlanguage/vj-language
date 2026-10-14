#!/usr/bin/env python3
"""Check the bounded LT-021.3 Stage Two tooling/docs/parity contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-stage-two-tooling-parity-2026-07-30.md"
AGGREGATE = ROOT / "scripts/checks/stages/check_vj_stage_two_tooling_parity.sh"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-021.3",
        "VJLANG-LT-021.4",
        "Naming",
        "Editor",
        "Formatter",
        "Documentation",
        "Parity",
        "check_vj_camelcase.py",
        "launch-stdlib",
        "check_vj_editor_grammar_contract.py",
        "vjfmt --check",
        "check_vj_stage_two_docs_contract.py",
        "check_vj_vm_native_parity.py",
        "testStageTwoPromotedCapabilityUsers.vj",
        "check_vj_stage_two_tooling_parity.sh",
        "Full Stage 11 whole-surface",
    )
    missing = [phrase for phrase in required if phrase not in text]
    errors = [f"contract missing: {phrase}" for phrase in missing]

    if not AGGREGATE.is_file():
        errors.append("aggregate script missing")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ Stage Two tooling: naming/editor/formatter/docs/parity lanes recorded")
    print("VJ Stage Two tooling: Stage 11 whole-surface debt excluded")
    return 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Check LT-034.5 Stage Four tool long-term regression preservation."""

from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-stage-four-tool-regression-preservation-2026-07-30.md"
FIXTURE = ROOT / "tests/misc/testStageFourToolProduct.vj"
GATE = ROOT / "scripts/checks/stages/check_vj_stage_four_tool_product_vm_native.sh"
MAKEFILE = ROOT / "Makefile"
FOUNDATION = ROOT / "tests/misc/testToolProductFixture.vj"


def main() -> int:
    errors: list[str] = []
    for path, label in (
        (CONTRACT, "034.5"),
        (FIXTURE, "fixture"),
        (GATE, "gate"),
        (MAKEFILE, "Makefile"),
        (FOUNDATION, "foundation tool fixture"),
    ):
        if not path.is_file():
            errors.append(f"missing {label}")

    if CONTRACT.is_file():
        text = CONTRACT.read_text(encoding="utf-8")
        for phrase in (
            "VJLANG-LT-034.5",
            "testStageFourToolProduct.vj",
            "check-vj-stage-four-tool",
            "testToolProductFixture.vj",
            "Preservation rules",
            "Forbidden",
        ):
            if phrase not in text:
                errors.append(f"034.5 missing: {phrase}")

    if MAKEFILE.is_file() and "check-vj-stage-four-tool:" not in MAKEFILE.read_text(
        encoding="utf-8"
    ):
        errors.append("Makefile missing check-vj-stage-four-tool")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    rc = subprocess.run(["bash", str(GATE)], cwd=str(ROOT)).returncode
    if rc != 0:
        return rc

    print("VJ Stage Four 034.5: tool regression identity preserved")
    print("VJ Stage Four 034.5: completes VJLANG-LT-034")
    return 0


if __name__ == "__main__":
    sys.exit(main())

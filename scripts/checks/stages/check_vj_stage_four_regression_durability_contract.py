#!/usr/bin/env python3
"""LT-037.3: Stage Four regression durability contract."""

from __future__ import annotations

from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[3]
DOC = ROOT / "docs/plan/vj-language-stage-four-regression-durability-2026-07-30.md"

REQUIRED = (
    "VJLANG-LT-037.3",
    "testStageFourServerProduct.vj",
    "testStageFourGameProduct.vj",
    "testStageFourToolProduct.vj",
    "check_vj_stage_four_server_regression_contract.py",
    "check_vj_stage_four_game_regression_contract.py",
    "check_vj_stage_four_tool_regression_contract.py",
    "Forbidden",
)


def main() -> int:
    if not DOC.is_file():
        print("ERROR: missing 037.3 durability doc")
        return 1
    text = DOC.read_text(encoding="utf-8")
    missing = [item for item in REQUIRED if item not in text]
    if missing:
        print("FAIL: missing durability phrases:", ", ".join(missing))
        return 1

    for script in (
        "scripts/checks/stages/check_vj_stage_four_server_regression_contract.py",
        "scripts/checks/stages/check_vj_stage_four_game_regression_contract.py",
        "scripts/checks/stages/check_vj_stage_four_tool_regression_contract.py",
    ):
        rc = subprocess.run(["python3", str(ROOT / script)], cwd=str(ROOT)).returncode
        if rc != 0:
            return rc

    print("PASS: Stage Four regression durability confirmed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

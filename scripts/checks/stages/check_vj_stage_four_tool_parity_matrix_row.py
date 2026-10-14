#!/usr/bin/env python3
"""LT-036.4: Stage Four tool parity matrix row preservation."""

from __future__ import annotations

from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[3]
ROW = ROOT / "docs/plan/vj-language-stage-four-tool-parity-matrix-row-2026-07-30.md"
MATRIX = ROOT / "docs/plan/vj-language-vm-native-parity-matrix-2026-07-29.md"
MAKEFILE = ROOT / "Makefile"


def main() -> int:
    errors: list[str] = []
    if not ROW.is_file():
        errors.append("missing 036.4 row doc")
    else:
        text = ROW.read_text(encoding="utf-8")
        for phrase in (
            "VJLANG-LT-036.4",
            "testStageFourToolProduct.vj",
            "testStageFourToolCli.vj",
            "check-vj-stage-four-tool-acceptance",
        ):
            if phrase not in text:
                errors.append(f"036.4 row missing: {phrase}")

    if not MATRIX.is_file():
        errors.append("missing foundation parity matrix")
    else:
        matrix = MATRIX.read_text(encoding="utf-8")
        for phrase in (
            "Stage Four tool",
            "testStageFourToolProduct.vj",
            "check-vj-stage-four-tool-acceptance",
        ):
            if phrase not in matrix:
                errors.append(f"parity matrix missing: {phrase}")

    if MAKEFILE.is_file() and "check-vj-stage-four-tool-acceptance:" not in MAKEFILE.read_text(
        encoding="utf-8"
    ):
        errors.append("Makefile missing check-vj-stage-four-tool-acceptance")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("PASS: Stage Four tool parity matrix row preserved")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

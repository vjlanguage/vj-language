#!/usr/bin/env python3
"""VJLANG-LT-034.1: Stage Four tool fixture requirements contract."""

from __future__ import annotations

from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
DOC = ROOT / "docs/plan/vj-language-stage-four-tool-fixture-requirements-2026-07-30.md"

REQUIRED = (
    "File scan",
    "Parse",
    "Diagnostic",
    "Parallel",
    "Cancel",
    "Progress",
    "Logging",
    "Exit codes",
    "testStageFourToolProduct.vj",
    "check-vj-stage-four-tool",
)


def main() -> int:
    text = DOC.read_text(encoding="utf-8")
    missing = [item for item in REQUIRED if item not in text]
    if missing:
        print("FAIL: missing Stage Four tool requirements:", ", ".join(missing))
        return 1
    print("PASS: Stage Four tool fixture requirements locked")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

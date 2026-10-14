#!/usr/bin/env python3
"""LT-037.4: Stage Four root-cause log contract."""

from __future__ import annotations

from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
DOC = ROOT / "docs/plan/vj-language-stage-four-root-cause-log-2026-07-30.md"

REQUIRED = (
    "VJLANG-LT-037.4",
    "S4-RC-001",
    "S4-RC-002",
    "S4-RC-003",
    "S4-RC-004",
    "path_lexical.cpp",
    "HOST-001",
    "OWN-001",
    "Acceptance rule",
)


def main() -> int:
    text = DOC.read_text(encoding="utf-8")
    missing = [item for item in REQUIRED if item not in text]
    if missing:
        print("FAIL: missing root-cause log phrases:", ", ".join(missing))
        return 1
    print("PASS: Stage Four root-cause log recorded")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

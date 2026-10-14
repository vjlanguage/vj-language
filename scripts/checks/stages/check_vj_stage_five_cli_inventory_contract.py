#!/usr/bin/env python3
"""LT-038.1–038.3: Stage Five CLI inventory contract."""

from __future__ import annotations

from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
DOC = ROOT / "docs/plan/vj-language-stage-five-cli-inventory-2026-07-30.md"

REQUIRED = (
    "VJLANG-LT-038.1",
    "VJLANG-LT-038.2",
    "VJLANG-LT-038.3",
    "vj run",
    "vj build",
    "vj test",
    "vjfmt",
    "vj lex",
    "vj dump",
    "vj debug",
    "vj profile",
    "vjpm",
    "Public stable",
    "Explicitly excluded until promotion",
    "Unknown command",
    "check-vj-stage-five-cli-inventory",
)


def main() -> int:
    text = DOC.read_text(encoding="utf-8")
    missing = [item for item in REQUIRED if item not in text]
    if missing:
        print("FAIL: missing CLI inventory phrases:", ", ".join(missing))
        return 1
    print("PASS: Stage Five CLI inventory locked")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

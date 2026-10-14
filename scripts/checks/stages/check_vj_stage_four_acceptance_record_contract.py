#!/usr/bin/env python3
"""LT-037.5: Stage Four acceptance change-record contract."""

from __future__ import annotations

from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
DOC = ROOT / "docs/completed/vj-language-stage-four-acceptance-2026-07-30.md"

REQUIRED = (
    "VJLANG-LT-037.5",
    "VJLANG-LT-028",
    "VJLANG-LT-037",
    "check-vj-stage-four-acceptance",
    "Explicit Non-claims",
    "HOST-001",
    "OWN-001",
    "Stage exit goal check",
)


def main() -> int:
    text = DOC.read_text(encoding="utf-8")
    missing = [item for item in REQUIRED if item not in text]
    if missing:
        print("FAIL: missing acceptance record phrases:", ", ".join(missing))
        return 1
    print("PASS: Stage Four acceptance change record present")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

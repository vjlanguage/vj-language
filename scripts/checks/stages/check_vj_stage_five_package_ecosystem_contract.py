#!/usr/bin/env python3
"""LT-040.1–040.4: Stage Five package ecosystem contract."""

from __future__ import annotations

from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
DOC = ROOT / "docs/plan/vj-language-stage-five-package-ecosystem-2026-07-30.md"

REQUIRED = (
    "VJLANG-LT-040.1",
    "VJLANG-LT-040.2",
    "VJLANG-LT-040.3",
    "VJLANG-LT-040.4",
    "VJLANG-LT-040.5",
    "vj.json",
    "vj.lock",
    "vj_packages",
    "file://",
    "fails closed",
    "Public remote registry",
    "Future ecosystem work",
    "check-vj-stage-five-package-ecosystem",
    "Forbidden",
)


def main() -> int:
    text = DOC.read_text(encoding="utf-8")
    missing = [item for item in REQUIRED if item not in text]
    if missing:
        print("FAIL: missing package ecosystem phrases:", ", ".join(missing))
        return 1
    print("PASS: Stage Five package ecosystem contract locked")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

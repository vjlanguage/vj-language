#!/usr/bin/env python3
"""Check LT-031.1 Stage Four game-loop fixture requirements."""

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-stage-four-game-fixture-requirements-2026-07-30.md"
FOUNDATION = ROOT / "tests/misc/testGameProductFixture.vj"


def main() -> int:
    errors: list[str] = []
    if not CONTRACT.is_file():
        print("ERROR: missing 031.1 contract")
        return 1
    if not FOUNDATION.is_file():
        errors.append("missing foundation game fixture")

    text = CONTRACT.read_text(encoding="utf-8")
    for phrase in (
        "VJLANG-LT-031.1",
        "031.2",
        "031.3",
        "031.4",
        "031.5",
        "Frame update",
        "Input",
        "State",
        "Resource",
        "Cancel",
        "Exit",
        "testStageFourGameProduct.vj",
        "testGameProductFixture.vj",
        "Non-goals",
        "hard-real-time",
        "033",
    ):
        if phrase not in text:
            errors.append(f"031.1 missing: {phrase}")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ Stage Four 031.1: game fixture requirements locked")
    print("VJ Stage Four 031.1: headless deterministic loop; graphics deferred to 033")
    return 0


if __name__ == "__main__":
    sys.exit(main())

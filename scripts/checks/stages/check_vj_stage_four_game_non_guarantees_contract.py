#!/usr/bin/env python3
"""Check LT-032.5 Stage Four game runtime non-guarantees."""

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
DOC = ROOT / "docs/plan/vj-language-stage-four-game-non-guarantees-2026-07-30.md"
BOUNDARIES = ROOT / "docs/plan/vj-language-stage-four-game-runtime-boundaries-2026-07-30.md"
FIXTURE = ROOT / "tests/misc/testStageFourGameRuntimeBoundaries.vj"


def main() -> int:
    errors: list[str] = []
    for path, label in ((DOC, "032.5"), (BOUNDARIES, "032.1-4"), (FIXTURE, "fixture")):
        if not path.is_file():
            errors.append(f"missing {label}")

    if DOC.is_file():
        text = DOC.read_text(encoding="utf-8")
        for phrase in (
            "VJLANG-LT-032.5",
            "Not guaranteed",
            "hard-real-time",
            "FPS",
            "033",
            "std.gc",
            "diagnostic",
            "026.5",
            "What is guaranteed",
        ):
            if phrase not in text:
                errors.append(f"032.5 missing: {phrase}")

    if FIXTURE.is_file():
        fx = FIXTURE.read_text(encoding="utf-8")
        for phrase in (
            "032.1",
            "032.2 frame-boundary metrics",
            "032.3 close asset task",
            "STAGE4_GAME_032",
            "std.gc",
        ):
            if phrase not in fx:
                errors.append(f"fixture missing: {phrase}")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ Stage Four 032.5: non-guarantees documented")
    print("VJ Stage Four 032.5: completes VJLANG-LT-032")
    return 0


if __name__ == "__main__":
    sys.exit(main())

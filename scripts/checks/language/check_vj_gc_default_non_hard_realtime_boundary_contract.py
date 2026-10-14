#!/usr/bin/env python3
"""Check LT-027.3 GC-default and non-hard-real-time boundary statement."""

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-gc-default-non-hard-realtime-boundary-2026-07-30.md"
FOUNDATION = ROOT / "docs/plan/vj-language-gc-realtime-contract-2026-07-29.md"
CLAIM = ROOT / "docs/plan/vj-language-perf-claim-wall-2026-07-30.md"
OBS_REF = ROOT / "docs/reference/vj-runtime-observability.md"
GC_H = ROOT / "include/vj/gc.hpp"


def main() -> int:
    errors: list[str] = []
    for path, label in (
        (CONTRACT, "027.3"),
        (FOUNDATION, "FOUNDATION-012"),
        (CLAIM, "026.5"),
        (OBS_REF, "027.2 reference"),
        (GC_H, "gc.h"),
    ):
        if not path.is_file():
            errors.append(f"missing {label}")

    if CONTRACT.is_file():
        text = CONTRACT.read_text(encoding="utf-8")
        for phrase in (
            "VJLANG-LT-027.3",
            "FOUNDATION-012",
            "026.5",
            "027.2",
            "mark-sweep",
            "GenGC",
            "Non-hard-real-time boundary",
            "Hard pause",
            "std.gc",
            "does not provide",
            "Stage Three exit goal",
        ):
            if phrase not in text:
                errors.append(f"027.3 contract missing: {phrase}")

        lowered = text.lower()
        for banned in (
            "guarantees hard-real-time",
            "hard pause bound of",
            "soft-real-time sla is",
        ):
            if banned in lowered:
                errors.append(f"027.3 must not assert: {banned}")

    if OBS_REF.is_file() and "027.3" not in OBS_REF.read_text(encoding="utf-8"):
        errors.append("027.2 reference must cite 027.3 boundary")

    if FOUNDATION.is_file():
        ftext = FOUNDATION.read_text(encoding="utf-8")
        if "hard real-time" not in ftext.lower() and "hard-real-time" not in ftext.lower():
            errors.append("FOUNDATION-012 must discuss hard-real-time")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ Stage Three 027.3: GC-default stated (mark-sweep)")
    print("VJ Stage Three 027.3: hard-real-time guarantees refused")
    print("VJ Stage Three 027.3: FOUNDATION-012 / 026.5 cross-linked")
    return 0


if __name__ == "__main__":
    sys.exit(main())

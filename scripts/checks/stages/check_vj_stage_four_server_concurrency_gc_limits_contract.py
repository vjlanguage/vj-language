#!/usr/bin/env python3
"""Check LT-030.5 Stage Four server concurrency/GC limits non-claims."""

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
LIMITS = ROOT / "docs/plan/vj-language-stage-four-server-concurrency-gc-limits-2026-07-30.md"
CONTRACT = ROOT / "docs/plan/vj-language-stage-four-server-concurrency-gc-2026-07-30.md"
FIXTURE = ROOT / "tests/misc/testStageFourServerConcurrencyGc.vj"


def main() -> int:
    errors: list[str] = []
    for path, label in ((LIMITS, "030.5"), (CONTRACT, "030.1-4"), (FIXTURE, "fixture")):
        if not path.is_file():
            errors.append(f"missing {label}")

    if LIMITS.is_file():
        text = LIMITS.read_text(encoding="utf-8")
        for phrase in (
            "VJLANG-LT-030.5",
            "Non-claims",
            "Owner-pumped",
            "hard-real-time",
            "027.3",
            "026.5",
            "QPS",
            "HA",
            "retain-not-close",
            "HTTP",
        ):
            if phrase not in text:
                errors.append(f"030.5 missing: {phrase}")

    if FIXTURE.is_file():
        fx = FIXTURE.read_text(encoding="utf-8")
        for phrase in (
            "030.1 cancel pending request",
            "030.2 close database",
            "030.3 exportReport",
            "030.4 restart spawn handle",
            "030.4 partial failure",
            "STAGE4_SERVER_030",
        ):
            if phrase not in fx:
                errors.append(f"fixture missing: {phrase}")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ Stage Four 030.5: limits/non-claims recorded")
    print("VJ Stage Four 030.5: no hard-RT / QPS / HA overclaim")
    return 0


if __name__ == "__main__":
    sys.exit(main())

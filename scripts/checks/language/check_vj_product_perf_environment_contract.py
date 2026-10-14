#!/usr/bin/env python3
"""Check the bounded LT-022.1 product performance environment contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-product-perf-environment-2026-07-30.md"
FIXTURES = (
    ROOT / "tests/misc/testServerProductFixture.vj",
    ROOT / "tests/misc/testGameProductFixture.vj",
    ROOT / "tests/misc/testToolProductFixture.vj",
    ROOT / "tests/misc/testStageTwoPromotedCapabilityUsers.vj",
)


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-022.1",
        "VJLANG-LT-022.2",
        "VJLANG-LT-022.5",
        "VJLANG-LT-026",
        "Reproducible environment record",
        "dateUtc",
        "hostOs",
        "hostArch",
        "buildMode",
        "vjVersion",
        "Canonical input set",
        "testServerProductFixture.vj",
        "testGameProductFixture.vj",
        "testToolProductFixture.vj",
        "testStageTwoPromotedCapabilityUsers.vj",
        "/usr/bin/time -p",
        "--no-cache",
        "**three** timed iterations",
        "Forbidden claims",
        "Hard-real-time",
        "portability",
        "Throughput/QPS/FPS",
    )
    missing = [phrase for phrase in required if phrase not in text]
    errors = [f"contract missing: {phrase}" for phrase in missing]

    for fixture in FIXTURES:
        if not fixture.is_file():
            errors.append(f"canonical input missing: {fixture.name}")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ product perf env: host metadata and canonical inputs recorded")
    print("VJ product perf env: time -p VM/native measurement commands recorded")
    print("VJ product perf env: portability/hard-real-time/QPS claims rejected")
    return 0


if __name__ == "__main__":
    sys.exit(main())

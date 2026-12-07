#!/usr/bin/env python3
"""Check the bounded LT-017.1 wall vs monotonic time contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-time-wall-monotonic-2026-07-30.md"
TIME_VJ = ROOT / "engine/vj/cpp/std/time.vj"
TIME_LIB = ROOT / "src/stdlib/time_lib.cpp"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-017.1",
        "Wall clock",
        "Monotonic clock",
        "std.time.now()",
        "std.time.nowMs()",
        "monoNowNs",
        "CLOCK_MONOTONIC",
        "QueryPerformanceCounter",
        "vj_time_nowNs",
        "sleep(ms)",
        "deltas as the supported elapsed-time API",
        "VJLANG-LT-017.2",
        "VJLANG-LT-017.5",
        "Express",
    )
    missing = [phrase for phrase in required if phrase not in text]
    errors = [f"contract missing: {phrase}" for phrase in missing]

    time_vj = TIME_VJ.read_text(encoding="utf-8")
    for phrase in ("export func now(", "export func nowMs(", "export func sleep("):
        if phrase not in time_vj:
            errors.append(f"std.time missing {phrase}")
    if "monoNowNs" in time_vj:
        # Allowed once implemented; contract still requires the name reserved.
        pass
    else:
        if "monoNowNs" not in text:
            errors.append("contract must name monoNowNs before export exists")

    time_lib = TIME_LIB.read_text(encoding="utf-8")
    for phrase in ("vj_time_now(", "vj_time_nowMs(", "vj_time_nowNs(", "CLOCK_MONOTONIC"):
        if phrase not in time_lib:
            errors.append(f"time_lib.cpp missing {phrase}")

    if "| API / symbol | Clock class | Public today | Notes |" not in text:
        errors.append("inventory table missing")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ time: wall now/nowMs vs monotonic monoNowNs split recorded")
    print("VJ time: C vj_time_nowNs MONOTONIC baseline recorded")
    print("VJ time: wall deltas for elapsed measurement rejected")
    return 0


if __name__ == "__main__":
    sys.exit(main())

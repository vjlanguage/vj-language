#!/usr/bin/env python3
"""Check the bounded LT-017.2 timezone/formatting contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-time-timezone-formatting-2026-07-30.md"
TIME_VJ = ROOT / "engine/vj/cpp/std/time.vj"
VM_TIME = ROOT / "src/vm/vm_stdlib_time.cpp"
UTC_FIXTURE = ROOT / "tests/stdlib/testFsTimeUtcContract.vj"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-017.2",
        "VJLANG-LT-017.1",
        "format(timestamp, pattern)",
        "formatUtc(timestamp, pattern)",
        "parse(timeStr, pattern)",
        "parseUtc(timeStr, pattern)",
        "localtime",
        "gmtime",
        "strftime",
        "strptime",
        "Empty string",
        "-1",
        "IANA timezone",
        "nowMs",
        "monoNowNs",
        "testFsTimeUtcContract.vj",
        "Windows",
        "VJLANG-LT-017.5",
    )
    missing = [phrase for phrase in required if phrase not in text]
    errors = [f"contract missing: {phrase}" for phrase in missing]

    time_vj = TIME_VJ.read_text(encoding="utf-8")
    for phrase in (
        "export func format(",
        "export func formatUtc(",
        "export func parse(",
        "export func parseUtc(",
    ):
        if phrase not in time_vj:
            errors.append(f"std.time missing {phrase}")

    vm = VM_TIME.read_text(encoding="utf-8")
    for phrase in ("localtime", "gmtime", "strftime", "strptime", "native_time_format_utc"):
        if phrase not in vm:
            errors.append(f"vm_stdlib_time.cpp missing {phrase}")

    if not UTC_FIXTURE.is_file():
        errors.append("missing testFsTimeUtcContract.vj")
    elif "formatUtc" not in UTC_FIXTURE.read_text(encoding="utf-8"):
        errors.append("UTC fixture must use formatUtc")

    if "| API | Zone | Pattern engine | Failure |" not in text:
        errors.append("API table missing")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ time formatting: local format/parse vs UTC formatUtc/parseUtc recorded")
    print("VJ time formatting: strftime/strptime failure sentinels recorded")
    print("VJ time formatting: IANA tzdb and monotonic formatting rejected")
    return 0


if __name__ == "__main__":
    sys.exit(main())

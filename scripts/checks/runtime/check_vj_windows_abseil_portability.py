#!/usr/bin/env python3
"""Verify the MinGW portability boundary for the directly-built Abseil slice."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
NANO = ROOT / "third_party/vendor/abseil/absl/random/internal/nanobenchmark.cc"
TIME_ZONE = ROOT / "third_party/vendor/abseil/absl/time/internal/cctz/src/time_zone_lookup.cc"


def validate(nano: str, time_zone: str) -> None:
    required_nano = (
        "#include <intrin.h>",
        "EmptyFunc(const void*, const FuncInput input)",
    )
    missing_nano = [phrase for phrase in required_nano if phrase not in nano]
    if missing_nano:
        raise ValueError(f"Abseil MinGW nanobenchmark owner is missing: {missing_nano[0]}")
    if "#if defined(_WIN32) && !defined(__MINGW32__)" not in time_zone:
        raise ValueError("Abseil cctz WinRT header is not excluded for MinGW")


def reject_mutations(nano: str, time_zone: str) -> None:
    for original, mutated in (
        ("#include <intrin.h>", "#include <missing-intrin.h>"),
        ("EmptyFunc(const void*, const FuncInput input)", "EmptyFunc(const void* arg, const FuncInput input)"),
    ):
        candidate = nano.replace(original, mutated, 1)
        try:
            validate(candidate, time_zone)
        except ValueError:
            continue
        raise ValueError(f"accepted invalid nanobenchmark mutation: {original}")

    candidate = time_zone.replace(
        "#if defined(_WIN32) && !defined(__MINGW32__)",
        "#if defined(_WIN32)",
        1,
    )
    try:
        validate(nano, candidate)
    except ValueError:
        return
    raise ValueError("accepted invalid MinGW cctz header mutation")


def main() -> int:
    nano = NANO.read_text(encoding="utf-8")
    time_zone = TIME_ZONE.read_text(encoding="utf-8")
    validate(nano, time_zone)
    reject_mutations(nano, time_zone)
    print("VJ Windows Abseil portability: positive contract PASS")
    print("VJ Windows Abseil portability: missing-intrin/unused-parameter/WinRT negatives PASS")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError) as error:
        print(f"FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)

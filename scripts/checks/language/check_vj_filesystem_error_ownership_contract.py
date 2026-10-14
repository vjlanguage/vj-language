#!/usr/bin/env python3
"""Check the bounded LT-011.3.3 filesystem error/ownership contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-filesystem-error-ownership-contract-2026-07-29.md"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-011.3.3",
        "VJ_EXCEPTION_IO_ERROR",
        "global `lastError`",
        "domain",
        "otherPath",
        "nativeCode",
        "invalidPath",
        "permissionDenied",
        "crossDevice",
        "outOfMemory",
        "checked filesystem operation",
        "one failure has one transport",
        "new -> open -> live -> close -> closed",
        "idempotent at the boundary",
        "GC finalization is a leak-safety fallback",
        "task capturing a handle",
        "copy-then-delete",
        "VM and native paths expose different error codes",
    )
    missing = [phrase for phrase in required if phrase not in text]
    if missing:
        for phrase in missing:
            print(f"ERROR: filesystem error/ownership contract is missing: {phrase}")
        return 1

    if text.count("| `") < 14:
        print("ERROR: stable filesystem error-code table is incomplete")
        return 1

    print("VJ filesystem errors: canonical owned record and stable code set recorded")
    print("VJ filesystem errors: compatibility sentinels and checked exception transport separated")
    print("VJ filesystem ownership: explicit close, task capture, GC fallback, and no global lastError recorded")
    return 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Check the bounded LT-019.4 invalid-use / double-close diagnostics contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-resource-invalid-use-diagnostics-2026-07-30.md"
GC = ROOT / "docs/plan/vj-language-resource-gc-abandoned-cleanup-2026-07-30.md"
OWNERSHIP = ROOT / "docs/plan/vj-language-resource-ownership-defer-2026-07-30.md"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-019.4",
        "VJLANG-LT-019.1",
        "VJLANG-LT-019.3",
        "VJLANG-LT-019.5",
        "Never reopen",
        "Fail closed on use-after-close",
        "Double close",
        "Idempotent full close",
        "Fail-closed second release",
        "invalidHandle",
        "closed",
        "invalidArgument",
        "Acquire failure is not closable",
        "Wrong-kind misuse fails closed",
        "Per-class diagnostic matrix",
        "resource.close(any)",
        "closeOnCancel",
        "undefined behavior",
    )
    missing = [phrase for phrase in required if phrase not in text]
    errors = [f"contract missing: {phrase}" for phrase in missing]

    if not GC.is_file():
        errors.append("019.3 GC contract missing")
    if not OWNERSHIP.is_file():
        errors.append("019.2 ownership contract missing")

    if "| Opaque object |" not in text:
        errors.append("opaque diagnostic row missing")
    if "| Integer slot |" not in text:
        errors.append("integer diagnostic row missing")
    if "| Path-scoped |" not in text:
        errors.append("path-scoped diagnostic row missing")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ resource diagnostics: invalid-use and double-close rules recorded")
    print("VJ resource diagnostics: opaque/int/path-scoped matrix recorded")
    print("VJ resource diagnostics: reopen and global resource.close rejected")
    return 0


if __name__ == "__main__":
    sys.exit(main())

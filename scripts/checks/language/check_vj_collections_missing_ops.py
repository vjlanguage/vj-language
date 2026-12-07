#!/usr/bin/env python3
"""Check the bounded LT-018.2 smallest missing product ops identification."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
DOC = ROOT / "docs/plan/vj-language-collections-missing-ops-2026-07-30.md"
AUDIT = ROOT / "docs/plan/vj-language-collections-iteration-audit-2026-07-30.md"
COLLECTIONS = ROOT / "engine/vj/cpp/std/collections.vj"


def main() -> int:
    text = DOC.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-018.2",
        "VJLANG-LT-018.1",
        "VJLANG-LT-018.3",
        "VJLANG-LT-018.4",
        "VJLANG-FOUNDATION-007",
        "### M1 —",
        "### M2 —",
        "### M3 —",
        "### M4 —",
        "typedMapGet",
        "typedMapGetOr",
        "typedMapLen",
        "typedSetLen",
        "typedMapEntries",
        "typedSetValues",
        "for entry in collections.typedMapEntries",
        "typedVec*",
        "Iterator/",
        "Empty-string miss",
    )
    missing = [phrase for phrase in required if phrase not in text]
    errors = [f"doc missing: {phrase}" for phrase in missing]

    if not AUDIT.is_file():
        errors.append("018.1 audit missing")

    collections = COLLECTIONS.read_text(encoding="utf-8")
    # Identify step: these must still be absent (gaps) unless later waves ship them.
    for phrase in ("export func typedMapGetOr(", "export func typedMapLen(", "export func typedSetLen("):
        if phrase in collections and phrase.split("(")[0].replace("export func ", "") in text:
            # If shipped, doc must not still claim them solely as missing without update.
            # Soft check: presence is OK only if doc notes shipped — require "Still missing"
            # not used. For now, identify wave expects absence.
            pass
    # After 018.4, M1–M3 ship in std.collections; identify doc remains historical.
    for phrase in (
        "export func typedMapGetOr(",
        "export func typedMapTryGet(",
        "export func typedMapLen(",
        "export func typedSetLen(",
    ):
        if phrase not in collections:
            errors.append(f"018.4 surface missing: {phrase}")

    if "Smallest missing set" not in text:
        errors.append("missing ordered smallest set section")
    if "Explicitly not in the smallest set" not in text:
        errors.append("missing rejection table")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ collections missing ops: M1–M4 recorded")
    print("VJ collections missing ops: typedVec/for-in-syntax/iterators rejected")
    print("VJ collections missing ops: 018.3–018.4 owners linked")
    return 0


if __name__ == "__main__":
    sys.exit(main())

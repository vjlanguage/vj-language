#!/usr/bin/env python3
"""Check the bounded LT-018.1 collections/iteration audit."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
AUDIT = ROOT / "docs/plan/vj-language-collections-iteration-audit-2026-07-30.md"
PRIOR = ROOT / "docs/plan/vj-language-collection-foundation-audit-2026-07-29.md"
COLLECTIONS = ROOT / "engine/vj/cpp/std/collections.vj"
ARRAY = ROOT / "engine/vj/cpp/std/array.vj"
FOR_FIXTURE = ROOT / "tests/misc/testForLoopContract.vj"
TYPED_FIXTURE = ROOT / "tests/misc/testTypedCollectionsVjValueContract.vj"


def main() -> int:
    text = AUDIT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-018.1",
        "VJLANG-LT-018.2",
        "VJLANG-FOUNDATION-007",
        "Arrays (`[T]`, `[T; N]`)",
        "Tuples",
        "typedMap*",
        "typedSet*",
        "vec*",
        "for item in array",
        "Iterator protocol",
        "string-handle",
        "testForLoopContract.vj",
        "testTypedCollectionsVjValueContract.vj",
        "Explicit non-goals retained",
    )
    missing = [phrase for phrase in required if phrase not in text]
    errors = [f"audit missing: {phrase}" for phrase in missing]

    if not PRIOR.is_file():
        errors.append("prior FOUNDATION-007 audit missing")

    collections = COLLECTIONS.read_text(encoding="utf-8")
    for phrase in (
        "export func typedMapNew(",
        "export func typedSetNew(",
        "export func mapNew(",
        "export func setNew(",
        "export func vecNew(",
    ):
        if phrase not in collections:
            errors.append(f"collections.vj missing {phrase}")

    array_vj = ARRAY.read_text(encoding="utf-8")
    for phrase in (
        "export func push<",
        "export func pop<",
        "export func contains<",
        "export func sort<",
    ):
        if phrase not in array_vj:
            errors.append(f"array.vj missing {phrase}")

    for_fixture = FOR_FIXTURE.read_text(encoding="utf-8")
    if "for item in values" not in for_fixture:
        errors.append("for-in array fixture missing")
    if "for (first, second) in tuples" not in for_fixture:
        errors.append("for-in tuple fixture missing")

    typed = TYPED_FIXTURE.read_text(encoding="utf-8")
    if "typedMapNew" not in typed or "typedSetNew" not in typed:
        errors.append("typed collection value fixture missing map/set coverage")

    if "### Arrays" not in text or "### Maps" not in text or "### Sets" not in text:
        errors.append("primary inventory sections missing")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ collections audit: arrays/tuples/maps/sets/vec inventory recorded")
    print("VJ collections audit: for-in vs typed-handle iteration gap recorded")
    print("VJ collections audit: 018.2–018.5 owners deferred")
    return 0


if __name__ == "__main__":
    sys.exit(main())

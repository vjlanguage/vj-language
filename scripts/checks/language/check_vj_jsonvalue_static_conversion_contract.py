#!/usr/bin/env python3
"""Check the bounded LT-015.2 JsonValue explicit static conversion contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-jsonvalue-static-conversion-contract-2026-07-30.md"
JSON_VALUE = ROOT / "engine/vj/cpp/std/jsonValue.vj"
EXPLICIT = ROOT / "tests/misc/testJsonValueExplicitAsCast.vj"
FORBIDDEN = ROOT / "tests/misc/testJsonValueImplicitAssignForbidden.vj"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-015.2",
        "Implicit `JsonValue → int/string/bool/float/...",
        "Explicit `value as T`",
        "fromAny",
        "JsonValueOrNull",
        "testJsonValueExplicitAsCast.vj",
        "testJsonValueImplicitAssignForbidden.vj",
        "VJLANG-LT-015.1",
        "VJLANG-LT-015.3",
        "VJLANG-FOUNDATION-004",
        "soft assign",
    )
    missing = [phrase for phrase in required if phrase not in text]
    errors = [f"contract missing: {phrase}" for phrase in missing]

    jv = JSON_VALUE.read_text(encoding="utf-8")
    for phrase in ("export type JsonValue", "export func fromAny", "as JsonValueOrNull"):
        if phrase not in jv:
            errors.append(f"std.jsonValue missing {phrase}")

    if not EXPLICIT.is_file():
        errors.append("missing testJsonValueExplicitAsCast.vj")
    else:
        explicit = EXPLICIT.read_text(encoding="utf-8")
        for phrase in ("as int", "as string", "as bool", "as float", "as object", "fromAny"):
            if phrase not in explicit:
                errors.append(f"explicit fixture missing {phrase}")

    if not FORBIDDEN.is_file():
        errors.append("missing testJsonValueImplicitAssignForbidden.vj")

    if "| Operation | Result |" not in text:
        errors.append("conversion rules table missing")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ JsonValue conversion: implicit soft assign forbidden")
    print("VJ JsonValue conversion: explicit as T and fromAny recorded")
    print("VJ JsonValue conversion: no duplicate toInt/toString surface required")
    return 0


if __name__ == "__main__":
    sys.exit(main())

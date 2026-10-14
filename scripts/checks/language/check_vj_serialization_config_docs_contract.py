#!/usr/bin/env python3
"""Check LT-015.5 documentation surfaces for serialization/configuration."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
LANG_REF = ROOT / "docs/reference/language-reference.md"
TYPES = ROOT / "docs/design/types.md"
BOUNDARY = ROOT / "docs/plan/vj-language-serialization-config-boundary-2026-07-30.md"
PRODUCT = ROOT / "docs/plan/vj-language-product-config-fixtures-2026-07-30.md"


def main() -> int:
    errors: list[str] = []
    lang = LANG_REF.read_text(encoding="utf-8")
    for phrase in (
        "std.jsonValue",
        "JsonValue",
        "jsonValue.fromAny",
        "std.env",
        "no public",
        "std.config",
        "| `std.jsonValue` |",
        "| `std.env` |",
    ):
        if phrase not in lang:
            errors.append(f"language-reference missing: {phrase}")

    types = TYPES.read_text(encoding="utf-8")
    for phrase in ("JsonValue", "jsonValue.fromAny", "std/jsonValue", "as int"):
        if phrase not in types:
            errors.append(f"types.md missing: {phrase}")

    for path, phrases in (
        (BOUNDARY, ("VJLANG-LT-015.1", "std.jsonValue", "std.env", "std.config")),
        (PRODUCT, ("VJLANG-LT-015.4", "testProductConfigFixtures.vj", "VJ_SERVER_CONFIG_PORT")),
    ):
        text = path.read_text(encoding="utf-8")
        for phrase in phrases:
            if phrase not in text:
                errors.append(f"{path.name} missing: {phrase}")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ serialization docs: language-reference lists jsonValue/env and config composition")
    print("VJ serialization docs: types.md JsonValue narrowing and plan contracts recorded")
    return 0


if __name__ == "__main__":
    sys.exit(main())

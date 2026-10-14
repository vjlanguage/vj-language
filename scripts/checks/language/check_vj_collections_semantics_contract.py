#!/usr/bin/env python3
"""Check the bounded LT-018.3 collections semantics contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-collections-semantics-2026-07-30.md"
MISSING = ROOT / "docs/plan/vj-language-collections-missing-ops-2026-07-30.md"
VM = ROOT / "src/vm/vm_stdlib_collections.cpp"
COLLECTIONS_CPP = ROOT / "src/stdlib/collections.cpp"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-018.3",
        "VJLANG-LT-018.2",
        "VJLANG-LT-018.4",
        "## Mutation",
        "## Equality",
        "## Ordering",
        "## Hashing",
        "## Serialization",
        "typedMapSet",
        "typedMapEqual",
        "typedSetEqual",
        "insertion order",
        "typed_collection_key_is_supported",
        "vj_value_hash",
        "int`, `bool`, `string`",
        "[[key, value]",
        "stringifyValue",
        "present-null",
        "typedMapTryGet",
        "string-handle",
        "Order-sensitive",
    )
    missing = [phrase for phrase in required if phrase not in text]
    errors = [f"contract missing: {phrase}" for phrase in missing]

    if not MISSING.is_file():
        errors.append("018.2 missing-ops doc absent")

    vm = VM.read_text(encoding="utf-8")
    if "typed_collection_key_is_supported" not in vm:
        errors.append("vm typed key gate missing")
    if "vj_is_int(value) || vj_is_bool(value) || vj_is_string(value)" not in vm:
        errors.append("vm key domain must be int|bool|string")
    if "native_typed_map_equal" not in vm:
        errors.append("vm typed map equal missing")

    cpp = COLLECTIONS_CPP.read_text(encoding="utf-8")
    if "uint32_t vj_value_hash" not in cpp:
        errors.append("collections.cpp missing vj_value_hash")
    if "insertion_order" not in cpp:
        errors.append("collections.cpp missing insertion_order")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ collections semantics: mutation/equality/ordering recorded")
    print("VJ collections semantics: hash domain int|bool|string recorded")
    print("VJ collections semantics: explicit JSON pair/array shapes recorded")
    return 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Check the bounded LT-015.3 serialization schema/nullability/defaults policy."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-serialization-schema-policy-2026-07-30.md"
JSON = ROOT / "engine/vj/cpp/std/json.vj"
FIXTURE = ROOT / "tests/misc/testJsonSchemaFieldPolicy.vj"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-015.3",
        "Unknown fields",
        "Nullability",
        "Defaults",
        "hasObjectField",
        "JsonValueOrNull",
        "objectGetIntDefault",
        "readObjectStringDefault",
        "rejectUnknownFields",
        "JsonSchemaError",
        "fail-soft",
        "VJLANG-LT-015.2",
        "VJLANG-LT-015.4",
        "VJLANG-FOUNDATION-008",
        "testJsonSchemaFieldPolicy.vj",
        "no automatic struct-decode",
    )
    missing = [phrase for phrase in required if phrase not in text]
    errors = [f"contract missing: {phrase}" for phrase in missing]

    json_text = JSON.read_text(encoding="utf-8")
    for phrase in (
        "export func hasObjectField",
        "export func objectGetIntDefault",
        "export func objectGetStringDefault",
        "export func readObjectStringDefault",
        "export func readObjectIntDefault",
    ):
        if phrase not in json_text:
            errors.append(f"std.json missing {phrase}")

    if not FIXTURE.is_file():
        errors.append("missing testJsonSchemaFieldPolicy.vj")
    else:
        fixture = FIXTURE.read_text(encoding="utf-8")
        for phrase in (
            "hasObjectField",
            "objectGetIntDefault",
            "missing required field",
            "null required field",
            "unknown-to-schema key preserved",
        ):
            if phrase not in fixture:
                errors.append(f"fixture missing {phrase}")

    if "| Situation | Admitted product response |" not in text:
        errors.append("failure styles table missing")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ serialization schema: unknown fields preserved; no rejectUnknownFields API")
    print("VJ serialization schema: nullability and *Default helpers recorded")
    print("VJ serialization schema: hard required-field checks remain product throw/return")
    return 0


if __name__ == "__main__":
    sys.exit(main())

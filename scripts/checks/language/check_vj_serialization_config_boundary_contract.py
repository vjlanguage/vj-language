#!/usr/bin/env python3
"""Check the bounded LT-015.1 serialization/configuration boundary contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-serialization-config-boundary-2026-07-30.md"
JSON = ROOT / "engine/vj/cpp/std/json.vj"
JSON_VALUE = ROOT / "engine/vj/cpp/std/jsonValue.vj"
ENV = ROOT / "engine/vj/cpp/std/env.vj"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-015.1",
        "std.json",
        "std.jsonValue",
        "JsonValue",
        "JsonValueOrNull",
        "fromAny",
        "std.env",
        "std.fs.read",
        "Text documents",
        "JSON text API",
        "JSON wire type",
        "Binary payloads",
        "Configuration ingress",
        "no public `std.config`",
        "first-class `Bytes`",
        "TOML/YAML/INI",
        "VJLANG-LT-015.2",
        "VJLANG-LT-015.3",
        "VJLANG-LT-015.4",
        "VJLANG-FOUNDATION-004",
        "VJLANG-FOUNDATION-005",
        "testJsonValueModuleContract.vj",
    )
    missing = [phrase for phrase in required if phrase not in text]
    errors = [f"contract missing: {phrase}" for phrase in missing]

    json_text = JSON.read_text(encoding="utf-8")
    jv_text = JSON_VALUE.read_text(encoding="utf-8")
    env_text = ENV.read_text(encoding="utf-8")
    for phrase in ("export func parse", "export func stringify", "export func parseValue"):
        if phrase not in json_text:
            errors.append(f"std.json missing {phrase}")
    for phrase in ("export type JsonValue", "export func fromAny"):
        if phrase not in jv_text:
            errors.append(f"std.jsonValue missing {phrase}")
    for phrase in ("export func get", "export func set"):
        if phrase not in env_text:
            errors.append(f"std.env missing {phrase}")

    if "| JSON text API |" not in text or "| Binary payloads |" not in text:
        errors.append("layer map table incomplete")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ serialization boundary: JSON text vs JsonValue wire layers recorded")
    print("VJ serialization boundary: text/env config ingress and binary gap recorded")
    print("VJ serialization boundary: TOML/YAML/INI and std.config remain non-goals")
    return 0


if __name__ == "__main__":
    sys.exit(main())

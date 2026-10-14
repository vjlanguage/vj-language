#!/usr/bin/env python3
"""Check the VJ value/type boundary contract and its evidence surface."""

from __future__ import annotations

import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-value-type-boundary-2026-07-29.json"


def fail(message: str) -> None:
    print(f"VJ value/type boundary: FAIL: {message}")
    raise SystemExit(1)


def main() -> int:
    try:
        contract = json.loads(CONTRACT.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        fail(f"cannot read contract: {exc}")

    if contract.get("version") != 1:
        fail("unsupported contract version")
    types = contract.get("types", {})
    required_types = {"any", "unknown", "object", "JsonValue", "nullable", "struct", "enum", "interface", "union"}
    if set(types) != required_types:
        fail(f"type matrix mismatch: expected {sorted(required_types)}, got {sorted(types)}")
    if types["any"]["requires_explicit_narrowing_to"] != "concrete_types":
        fail("any boundary is not hard")
    if types["unknown"]["public_annotation"]:
        fail("unknown must remain an internal inference state")
    if types["object"]["member_access"] != "allowed_and_projects_unknown":
        fail("object field reads must project unknown")
    if contract["rules"]["implicit_dynamic_conversion"] != "forbidden":
        fail("implicit dynamic conversion must remain forbidden")

    missing = []
    for group, paths in contract.get("verification", {}).items():
        for relative in paths:
            if not (ROOT / relative).is_file():
                missing.append(f"{group}: {relative}")
    if missing:
        fail("missing evidence files: " + ", ".join(missing))

    print("VJ value/type boundary: 9 type roles verified")
    print("VJ value/type boundary: hard-any, internal-unknown, strict object fields, and explicit dynamic conversion verified")
    print("VJ value/type boundary: compiler, VM/native, docs, and editor evidence paths verified")
    return 0


if __name__ == "__main__":
    sys.exit(main())

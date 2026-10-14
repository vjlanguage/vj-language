#!/usr/bin/env python3
"""Check the bounded VJ type-composition contract and its evidence paths."""

from __future__ import annotations

import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-type-composition-contract-2026-07-29.json"


def fail(message: str) -> None:
    print(f"VJ type composition: FAIL: {message}")
    raise SystemExit(1)


def main() -> int:
    try:
        contract = json.loads(CONTRACT.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        fail(f"cannot read contract: {exc}")

    composition = contract.get("composition", {})
    expected = {"generics", "constraints", "interfaces_impl", "function_types", "enum_payloads", "patterns", "operator_overloads"}
    if set(composition) != expected:
        fail(f"composition groups mismatch: expected {sorted(expected)}, got {sorted(composition)}")
    for name, group in composition.items():
        supported = set(group.get("supported", []))
        unsupported = set(group.get("unsupported", []))
        if not supported or not unsupported:
            fail(f"{name} must declare both supported and unsupported surfaces")
        if supported & unsupported:
            fail(f"{name} has overlapping supported/unsupported surfaces")

    rules = contract.get("global_rules", {})
    for rule in ("composition_is_explicit", "nominal_structs", "impl_is_required_for_interface_conformance", "dynamic_values_must_be_narrowed", "vm_native_semantics_match", "new_composition_surface_requires_owner_task"):
        if rules.get(rule) is not True:
            fail(f"global rule {rule} is not locked true")

    missing = []
    for group, paths in contract.get("verification", {}).items():
        for relative in paths:
            if not (ROOT / relative).is_file():
                missing.append(f"{group}: {relative}")
    if missing:
        fail("missing evidence files: " + ", ".join(missing))

    print("VJ type composition: 7 composition groups verified")
    print("VJ type composition: supported and unsupported surfaces are disjoint")
    print("VJ type composition: explicit composition, nominal structs, impl conformance, narrowing, and VM/native parity locked")
    return 0


if __name__ == "__main__":
    sys.exit(main())

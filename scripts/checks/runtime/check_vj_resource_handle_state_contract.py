#!/usr/bin/env python3
"""Check the P3-02 canonical externally-owned handle state vocabulary."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
HEADER = ROOT / "include/vj/runtime/ownership.hpp"
CONTRACT = ROOT / "docs/design/vj-runtime-resource-handle-state-contract-2026-08-31.md"
INVENTORY = ROOT / "docs/design/vj-runtime-resource-handle-inventory-contract-2026-08-31.md"


def main() -> int:
    header = HEADER.read_text(encoding="utf-8")
    contract = CONTRACT.read_text(encoding="utf-8")
    errors: list[str] = []

    for state in ("Owned", "Borrowed", "Moved", "Closed", "Invalid"):
        if f"    {state}," not in header:
            errors.append(f"C++ ownership header missing HandleState::{state}")
        if f"| `{state}` |" not in contract:
            errors.append(f"state contract missing {state} row")

    for phrase in (
        "HandleState",
        "successful acquisition: `Invalid → Owned`",
        "explicit transfer: source `Owned → Moved`",
        "explicit release: `Owned → Closed`",
        "`Borrowed` is a view state, not a release state",
        "may reopen a closed handle",
        "retain/release for futures",
        "global-release rules",
    ):
        if phrase not in contract:
            errors.append(f"state contract missing: {phrase}")

    if not INVENTORY.is_file():
        errors.append("P3-02 inventory contract is missing")

    # Negative guard: the shared vocabulary must not become a hidden global
    # close API or a promise that every domain has the same error shape.
    for forbidden in ("resource.close(any)", "global ResourceError", "auto-reopen"):
        if forbidden in contract:
            errors.append(f"forbidden compatibility/global behavior documented: {forbidden}")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ P3-02 states: owned/borrowed/moved/closed/invalid vocabulary verified")
    print("VJ P3-02 states: acquisition, borrow, transfer, release transitions verified")
    print("VJ P3-02 states: no-reopen and no-global-release rules enforced")
    return 0


if __name__ == "__main__":
    sys.exit(main())

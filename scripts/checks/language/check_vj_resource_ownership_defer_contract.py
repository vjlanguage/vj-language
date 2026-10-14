#!/usr/bin/env python3
"""Check the bounded LT-019.2 ownership/defer contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-resource-ownership-defer-2026-07-30.md"
INVENTORY = ROOT / "docs/plan/vj-language-resource-handle-inventory-2026-07-30.md"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-019.2",
        "VJLANG-LT-019.1",
        "VJLANG-LT-019.3",
        "Primary protocol",
        "defer socket.close",
        "defer process.close",
        "defer task.close",
        "defer db.close",
        "resultFree",
        "typedMapFree",
        "Path-scoped non-handles",
        "Task capture retains, does not close",
        "closeOnCancel",
        "GC is not the product cleanup protocol",
        "global `resource.close",
        "std.fs",
    )
    missing = [phrase for phrase in required if phrase not in text]
    errors = [f"contract missing: {phrase}" for phrase in missing]

    if not INVENTORY.is_file():
        errors.append("019.1 inventory missing")

    if "### Opaque object handles" not in text:
        errors.append("opaque recipe section missing")
    if "### Integer slot handles" not in text:
        errors.append("integer recipe section missing")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ resource ownership: defer-first protocol recorded")
    print("VJ resource ownership: opaque/int/path-scoped recipes recorded")
    print("VJ resource ownership: GC-as-cleanup and auto-close-on-cancel rejected")
    return 0


if __name__ == "__main__":
    sys.exit(main())

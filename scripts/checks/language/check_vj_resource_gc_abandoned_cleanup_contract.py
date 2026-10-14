#!/usr/bin/env python3
"""Check the bounded LT-019.3 GC / abandoned-handle cleanup contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-resource-gc-abandoned-cleanup-2026-07-30.md"
OWNERSHIP = ROOT / "docs/plan/vj-language-resource-ownership-defer-2026-07-30.md"
INVENTORY = ROOT / "docs/plan/vj-language-resource-handle-inventory-2026-07-30.md"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-019.3",
        "VJLANG-LT-019.1",
        "VJLANG-LT-019.2",
        "VJLANG-LT-019.4",
        "Primary rule",
        "Explicit `defer` close",
        "GC_FLAG_FINALIZER",
        "leak-safety",
        "Opaque object handles",
        "Integer slot handles",
        "Path-scoped non-handles",
        "exactly once",
        "owner registries",
        "vj_native_db_cleanup",
        "closeOnCancel",
        "resultFree",
        "Teaching GC finalizers as the normal",
        "Auto-close of all captured resources",
    )
    missing = [phrase for phrase in required if phrase not in text]
    errors = [f"contract missing: {phrase}" for phrase in missing]

    if not OWNERSHIP.is_file():
        errors.append("019.2 ownership contract missing")
    if not INVENTORY.is_file():
        errors.append("019.1 inventory missing")

    if "### Opaque object handles" not in text:
        errors.append("opaque GC section missing")
    if "### Integer slot handles" not in text:
        errors.append("integer abandoned section missing")
    if "## Layers (ordered)" not in text:
        errors.append("layered cleanup model missing")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ resource GC: layered cleanup model recorded")
    print("VJ resource GC: opaque finalizer vs int abandoned sweep recorded")
    print("VJ resource GC: product defer path kept distinct from safety teardown")
    return 0


if __name__ == "__main__":
    sys.exit(main())

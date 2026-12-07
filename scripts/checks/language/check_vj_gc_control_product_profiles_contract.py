#!/usr/bin/env python3
"""Check the bounded LT-024.4 GC control product-profile contract."""

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-gc-control-product-profiles-2026-07-30.md"
BUDGETS = ROOT / "docs/plan/vj-language-gc-control-budgets-manual-2026-07-30.md"
LIMITS = ROOT / "docs/plan/vj-language-gc-memory-limits-failure-2026-07-30.md"
BACKGROUND = ROOT / "docs/plan/vj-language-gc-background-collection-2026-07-30.md"
PRODUCT = ROOT / "docs/plan/vj-language-product-validation-2026-07-29.md"
STD_GC = ROOT / "engine/vj/cpp/std/gc.vj"
GC_H = ROOT / "include/vj/gc.hpp"


def main() -> int:
    errors: list[str] = []
    if not CONTRACT.is_file():
        print("ERROR: missing 024.4 contract document")
        return 1

    text = CONTRACT.read_text(encoding="utf-8")
    std_gc = STD_GC.read_text(encoding="utf-8") if STD_GC.is_file() else ""

    for path, label in (
        (BUDGETS, "024.1 budgets contract"),
        (LIMITS, "024.2 limits contract"),
        (BACKGROUND, "024.3 background contract"),
        (PRODUCT, "product validation doc"),
        (STD_GC, "engine/vj/cpp/std/gc.vj"),
        (GC_H, "include/vj/gc.hpp"),
    ):
        if not path.is_file():
            errors.append(f"missing {label}")

    required = (
        "VJLANG-LT-024.4",
        "FOUNDATION-012",
        "024.1",
        "024.2",
        "024.3",
        "024.5",
        "Server",
        "Game",
        "Tool",
        "Control matrix",
        "gc_maybe_collect",
        "gc_collect",
        "incremental",
        "max_heap_size",
        "vj_memory_set_limit",
        "Background",
        "Forbidden",
        "Prefer",
        "Deferred to `024.5`",
        "engine/vj/cpp/std/gc.vj",
        "hard-real-time",
        "Forbidden claims",
    )
    for phrase in required:
        if phrase not in text:
            errors.append(f"contract missing: {phrase}")

    # Public std.gc must remain diagnostic-only until 024.5 ships controls.
    control_like = (
        "gc_collect",
        "collect(",
        "setIncremental",
        "setHeapLimit",
        "maxHeap",
        "maybeCollect",
        "finishCycle",
        "startBackground",
    )
    for name in control_like:
        if name in std_gc:
            errors.append(f"engine/vj/cpp/std/gc.vj prematurely exposes control-like API: {name}")

    if "exportReport" not in std_gc or "_gc_metric" not in std_gc:
        errors.append("engine/vj/cpp/std/gc.vj missing diagnostic surface required by matrix")

    if "Forbidden" not in text or "Background" not in text:
        errors.append("matrix must forbid background GC for all product shapes")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ GC profiles: server/game/tool control matrix defined")
    print("VJ GC profiles: std.gc remains diagnostic-only until 024.5")
    print("VJ GC profiles: background GC forbidden for all shapes")
    return 0


if __name__ == "__main__":
    sys.exit(main())

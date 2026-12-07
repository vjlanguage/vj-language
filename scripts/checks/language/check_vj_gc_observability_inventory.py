#!/usr/bin/env python3
"""Check the bounded LT-023.1 GC observability inventory."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
INVENTORY = ROOT / "docs/plan/vj-language-gc-observability-inventory-2026-07-30.md"
GC_H = ROOT / "include/vj/gc.hpp"


def main() -> int:
    text = INVENTORY.read_text(encoding="utf-8")
    gc_h = GC_H.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-023.1",
        "VJLANG-LT-023.2",
        "VJLANG-LT-023.3",
        "Active collector path",
        "gc_create",
        "GenGC",
        "std.gc",
        "VJLANG-LT-023.3",
        "current_heap_size",
        "peak_heap_size",
        "total_allocated",
        "live_objects",
        "total_gc_time_us",
        "last_gc_time_us",
        "incremental_steps",
        "GCRoot",
        "Root count API",
        "gc_register_finalizer",
        "Pending finalizer queue depth",
        "vj_runtime_get_stats",
        "Hard pause bound",
        "Allocation rate",
    )
    errors = [f"inventory missing: {p}" for p in required if p not in text]

    for phrase in (
        "current_heap_size",
        "total_gc_time_us",
        "incremental_steps",
        "live_objects",
        "gc_get_stats",
        "GC_ROOT_STACK",
        "gc_register_finalizer",
    ):
        if phrase not in gc_h:
            errors.append(f"gc.h missing expected symbol text: {phrase}")

    if "engine/vj/cpp/std/gc.vj" not in text and "Present" not in text:
        errors.append("inventory must record std.gc presence after 023.3")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ GC observability inventory: active GCStats path recorded")
    print("VJ GC observability inventory: heap/alloc/pause/root/finalizer gaps recorded")
    print("VJ GC observability inventory: std.gc exposure recorded for 023.3")
    return 0


if __name__ == "__main__":
    sys.exit(main())

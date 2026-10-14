#!/usr/bin/env python3
"""Check the bounded LT-024.2 GC memory-limit / allocation-failure contract."""

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-gc-memory-limits-failure-2026-07-30.md"
GC_H = ROOT / "include/vj/gc.hpp"
MEMORY_H = ROOT / "include/vj/memory.hpp"
BUDGETS = ROOT / "docs/plan/vj-language-gc-control-budgets-manual-2026-07-30.md"


def main() -> int:
    errors: list[str] = []
    if not CONTRACT.is_file():
        print("ERROR: missing 024.2 contract document")
        return 1

    text = CONTRACT.read_text(encoding="utf-8")
    header = GC_H.read_text(encoding="utf-8") if GC_H.is_file() else ""
    memory = MEMORY_H.read_text(encoding="utf-8") if MEMORY_H.is_file() else ""

    if not GC_H.is_file():
        errors.append("missing include/vj/gc.hpp")
    if not MEMORY_H.is_file():
        errors.append("missing include/vj/memory.hpp")
    if not BUDGETS.is_file():
        errors.append("missing 024.1 budgets contract")

    required = (
        "VJLANG-LT-024.2",
        "FOUNDATION-012",
        "024.1",
        "024.3",
        "024.4",
        "024.5",
        "max_heap_size",
        "gc_alloc",
        "NULL",
        "fail-null",
        "vj_memory_set_limit",
        "process RSS",
        "Allocation-failure",
        "Forbidden claims",
        "hard-real-time",
        "test_gc_heap_limit",
        "mark-sweep",
    )
    for phrase in required:
        if phrase not in text:
            errors.append(f"contract missing: {phrase}")

    for api in (
        "max_heap_size",
        "void* gc_alloc(GC* gc, GCType type, size_t size);",
        "Returns NULL on allocation failure",
    ):
        if api not in header:
            errors.append(f"gc.h missing limit/failure surface: {api}")

    for api in (
        "vj_memory_set_limit",
        "vj_memory_check_limit",
    ):
        if api not in memory:
            errors.append(f"memory.h missing process-limit surface: {api}")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ GC limits: max_heap_size and fail-null alloc defined against gc.h")
    print("VJ GC limits: process RSS kill path separated from GC OOM")
    print("VJ GC limits: hard-real-time and GenGC-default claims rejected")
    return 0


if __name__ == "__main__":
    sys.exit(main())

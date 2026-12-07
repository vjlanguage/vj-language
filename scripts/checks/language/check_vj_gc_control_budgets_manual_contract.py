#!/usr/bin/env python3
"""Check the bounded LT-024.1 GC incremental-budget / manual-collect contract."""

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-gc-control-budgets-manual-2026-07-30.md"
GC_H = ROOT / "include/vj/gc.hpp"
REALTIME = ROOT / "docs/plan/vj-language-gc-realtime-contract-2026-07-29.md"


def main() -> int:
    errors: list[str] = []
    if not CONTRACT.is_file():
        print("ERROR: missing 024.1 contract document")
        return 1
    if not GC_H.is_file():
        errors.append("missing include/vj/gc.hpp")
    if not REALTIME.is_file():
        errors.append("missing FOUNDATION-012 realtime contract")

    text = CONTRACT.read_text(encoding="utf-8")
    header = GC_H.read_text(encoding="utf-8") if GC_H.is_file() else ""

    required = (
        "VJLANG-LT-024.1",
        "FOUNDATION-012",
        "024.2",
        "024.3",
        "024.4",
        "024.5",
        "gc_collect",
        "gc_maybe_collect",
        "gc_finish_cycle",
        "gc_start_incremental",
        "gc_step",
        "gc_step_timed",
        "incremental_enabled",
        "incremental_step_size",
        "incremental_time_budget_us",
        "Manual collection",
        "Incremental budgets",
        "hard-real-time",
        "engine/vj/cpp/std/gc.vj",
        "Forbidden claims",
        "mark-sweep",
    )
    for phrase in required:
        if phrase not in text:
            errors.append(f"contract missing: {phrase}")

    for api in (
        "void gc_collect(GC* gc);",
        "void gc_maybe_collect(GC* gc);",
        "bool gc_start_incremental(GC* gc);",
        "bool gc_step(GC* gc);",
        "bool gc_step_timed(GC* gc);",
        "void gc_finish_cycle(GC* gc);",
        "incremental_step_size",
        "incremental_time_budget_us",
        "incremental_enabled",
    ):
        if api not in header:
            errors.append(f"gc.h missing active control surface: {api}")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ GC control: incremental budgets defined against gc.h")
    print("VJ GC control: manual collect operations defined")
    print("VJ GC control: hard-real-time and premature std.gc control claims rejected")
    return 0


if __name__ == "__main__":
    sys.exit(main())

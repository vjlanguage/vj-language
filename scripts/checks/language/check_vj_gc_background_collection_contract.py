#!/usr/bin/env python3
"""Check the bounded LT-024.3 GC background-collection policy contract."""

from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-gc-background-collection-2026-07-30.md"
GC_H = ROOT / "include/vj/gc.hpp"
GEN_GC_H = ROOT / "include/vj/gen_gc.hpp"
LIMITS = ROOT / "docs/plan/vj-language-gc-memory-limits-failure-2026-07-30.md"
BUDGETS = ROOT / "docs/plan/vj-language-gc-control-budgets-manual-2026-07-30.md"


def main() -> int:
    errors: list[str] = []
    if not CONTRACT.is_file():
        print("ERROR: missing 024.3 contract document")
        return 1

    text = CONTRACT.read_text(encoding="utf-8")
    header = GC_H.read_text(encoding="utf-8") if GC_H.is_file() else ""
    gen = GEN_GC_H.read_text(encoding="utf-8") if GEN_GC_H.is_file() else ""

    for path, label in (
        (GC_H, "include/vj/gc.hpp"),
        (GEN_GC_H, "include/vj/gen_gc.hpp"),
        (LIMITS, "024.2 limits contract"),
        (BUDGETS, "024.1 budgets contract"),
    ):
        if not path.is_file():
            errors.append(f"missing {label}")

    required = (
        "VJLANG-LT-024.3",
        "FOUNDATION-012",
        "024.1",
        "024.2",
        "024.4",
        "024.5",
        "background GC thread",
        "Not supported",
        "mutator-cooperative",
        "gc_maybe_collect",
        "gc_step",
        "concurrent_marking",
        "GenGC",
        "Forbidden claims",
        "hard pause",
        "mark-sweep",
    )
    for phrase in required:
        if phrase not in text:
            errors.append(f"contract missing: {phrase}")

    # Active gc.h must expose mutator-driven collect/step, not a background worker API.
    for api in ("gc_collect", "gc_maybe_collect", "gc_step", "gc_step_timed", "gc_start_incremental"):
        if api not in header:
            errors.append(f"gc.h missing mutator-driven API: {api}")

    forbidden_active = (
        r"\bgc_start_background\b",
        r"\bgc_background\b",
        r"\bgc_set_background\b",
        r"\bgc_spawn_collector\b",
    )
    for pattern in forbidden_active:
        if re.search(pattern, header):
            errors.append(f"gc.h unexpectedly exposes background API matching {pattern}")

    if "concurrent_marking" not in gen or "concurrent_workers" not in gen:
        errors.append("gen_gc.hpp missing deferred concurrent knobs to classify")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ GC background: active path has no background collector thread")
    print("VJ GC background: incremental defined as mutator-cooperative")
    print("VJ GC background: GenGC concurrent knobs deferred from product ABI")
    return 0


if __name__ == "__main__":
    sys.exit(main())

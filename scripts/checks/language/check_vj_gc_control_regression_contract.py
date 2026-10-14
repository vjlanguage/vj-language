#!/usr/bin/env python3
"""Check the bounded LT-024.5 GC control regression contract."""

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-gc-control-regression-2026-07-30.md"
TEST_GC = ROOT / "tests/runtime/test_gc.cpp"
STD_GC = ROOT / "stdlib/std/gc.vj"
PROFILES = ROOT / "docs/plan/vj-language-gc-control-product-profiles-2026-07-30.md"
GC_H = ROOT / "include/vj/gc.hpp"


def main() -> int:
    errors: list[str] = []
    if not CONTRACT.is_file():
        print("ERROR: missing 024.5 contract document")
        return 1

    text = CONTRACT.read_text(encoding="utf-8")
    tests = TEST_GC.read_text(encoding="utf-8") if TEST_GC.is_file() else ""
    std_gc = STD_GC.read_text(encoding="utf-8") if STD_GC.is_file() else ""

    for path, label in (
        (TEST_GC, "tests/runtime/test_gc.cpp"),
        (STD_GC, "stdlib/std/gc.vj"),
        (PROFILES, "024.4 product profiles"),
        (GC_H, "include/vj/gc.hpp"),
    ):
        if not path.is_file():
            errors.append(f"missing {label}")

    required = (
        "VJLANG-LT-024.5",
        "FOUNDATION-012",
        "024.1",
        "024.2",
        "024.3",
        "024.4",
        "Supported-control → regression map",
        "test_gc_maybe_collect",
        "test_gc_collect_unreachable",
        "test_gc_start_incremental",
        "test_gc_incremental_config",
        "test_gc_step_timed",
        "test_gc_heap_limit",
        "test_gc_control_product_matrix",
        "Not shipped",
        "diagnostic-only",
        "Forbidden claims",
        "zig build test-gc",
    )
    for phrase in required:
        if phrase not in text:
            errors.append(f"contract missing: {phrase}")

    required_tests = (
        "void test_gc_maybe_collect(void)",
        "void test_gc_collect_unreachable(void)",
        "void test_gc_start_incremental(void)",
        "void test_gc_incremental_config(void)",
        "void test_gc_step_timed(void)",
        "void test_gc_heap_limit(void)",
        "void test_gc_control_product_matrix(void)",
        "TEST_RUN(test_gc_control_product_matrix)",
    )
    for needle in required_tests:
        if needle not in tests:
            errors.append(f"test_gc.cpp missing: {needle}")

    # Matrix body must exercise the four supported control families.
    matrix_start = tests.find("void test_gc_control_product_matrix(void)")
    if matrix_start < 0:
        errors.append("matrix test not found")
    else:
        matrix = tests[matrix_start : matrix_start + 3500]
        for api in ("gc_collect", "gc_maybe_collect", "gc_finish_cycle", "max_heap_size"):
            if api not in matrix:
                errors.append(f"matrix test must exercise {api}")

    for name in (
        "gc_collect",
        "collect(",
        "setIncremental",
        "setHeapLimit",
        "maxHeap",
        "maybeCollect",
        "finishCycle",
        "startBackground",
    ):
        if name in std_gc:
            errors.append(f"stdlib/std/gc.vj must stay diagnostic-only; found {name}")

    if "exportReport" not in std_gc or "_gc_metric" not in std_gc:
        errors.append("stdlib/std/gc.vj missing diagnostic surface")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ GC control regression: supported controls mapped to test-gc")
    print("VJ GC control regression: product matrix test present")
    print("VJ GC control regression: std.gc remains diagnostic-only (no shim)")
    return 0


if __name__ == "__main__":
    sys.exit(main())

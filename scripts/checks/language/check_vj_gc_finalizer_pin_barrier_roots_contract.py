#!/usr/bin/env python3
"""Check the bounded LT-025.4 finalizer/pin/barrier/root verification contract."""

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-gc-finalizer-pin-barrier-roots-2026-07-30.md"
TEST_GC = ROOT / "tests/runtime/test_gc.cpp"
GC_H = ROOT / "include/vj/gc.hpp"
VM_CPP = ROOT / "src/vm/vm.cpp"
ABANDONED = ROOT / "docs/plan/vj-language-resource-gc-abandoned-cleanup-2026-07-30.md"


def main() -> int:
    errors: list[str] = []
    if not CONTRACT.is_file():
        print("ERROR: missing 025.4 contract document")
        return 1

    text = CONTRACT.read_text(encoding="utf-8")
    tests = TEST_GC.read_text(encoding="utf-8") if TEST_GC.is_file() else ""
    header = GC_H.read_text(encoding="utf-8") if GC_H.is_file() else ""
    vm = VM_CPP.read_text(encoding="utf-8") if VM_CPP.is_file() else ""

    for path, label in (
        (TEST_GC, "tests/runtime/test_gc.cpp"),
        (GC_H, "include/vj/gc.hpp"),
        (VM_CPP, "src/vm/vm.cpp"),
        (ABANDONED, "019.3 abandoned cleanup"),
    ):
        if not path.is_file():
            errors.append(f"missing {label}")

    for phrase in (
        "VJLANG-LT-025.4",
        "025.1",
        "025.3",
        "025.5",
        "FOUNDATION-012",
        "019.3",
        "gc_pin",
        "gc_write_barrier",
        "GC_FLAG_FINALIZER",
        "gc_push_root",
        "test_gc_finalizer_pin_barrier_roots",
        "Product vs safety",
        "leak-safety",
        "vj_vm_collect_garbage",
        "Forbidden",
    ):
        if phrase not in text:
            errors.append(f"contract missing: {phrase}")

    for api in (
        "void gc_pin(GCObject* object);",
        "void gc_unpin(GCObject* object);",
        "void gc_write_barrier(GC* gc, GCObject* parent, GCObject* child);",
        "void gc_register_finalizer(GC* gc, GCType type, GCFinalizer finalizer);",
        "void gc_push_root(GC* gc, GCObject** location, const char* name);",
        "GC_FLAG_FINALIZER",
    ):
        if api not in header:
            errors.append(f"gc.h missing: {api}")

    for needle in (
        "void test_gc_pin_unpin(void)",
        "void test_gc_finalizer(void)",
        "void test_gc_write_barrier(void)",
        "void test_gc_push_pop_root(void)",
        "void test_gc_finalizer_pin_barrier_roots(void)",
        "TEST_RUN(test_gc_finalizer_pin_barrier_roots)",
    ):
        if needle not in tests:
            errors.append(f"test_gc.cpp missing: {needle}")

    matrix_start = tests.find("void test_gc_finalizer_pin_barrier_roots(void)")
    if matrix_start < 0:
        errors.append("matrix test not found")
    else:
        matrix = tests[matrix_start : matrix_start + 4500]
        for api in ("gc_push_root", "gc_pin", "GC_FLAG_FINALIZER", "gc_write_barrier"):
            if api not in matrix:
                errors.append(f"matrix test must exercise {api}")

    for needle in (
        "vj_vm_collect_garbage",
        "open_upvalues",
        "constant_caches",
        "vj_stdlib_collections_mark_roots",
    ):
        if needle not in vm:
            errors.append(f"vm.cpp missing root-set anchor: {needle}")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ GC 025.4: finalizer/pin/barrier/root map verified")
    print("VJ GC 025.4: consolidated matrix test present")
    print("VJ GC 025.4: finalizers classified as leak-safety not product close")
    return 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Check the bounded LT-025.1 long-lived retention audit contract."""

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
AUDIT = ROOT / "docs/plan/vj-language-long-lived-retention-audit-2026-07-30.md"
VM_CPP = ROOT / "src/vm/vm.cpp"
COLLECTIONS = ROOT / "src/vm/vm_stdlib_collections.cpp"
NATIVE = ROOT / "src/runtime/vj_native_runtime.cpp"
STACK = ROOT / "src/vm/stack.cpp"


def main() -> int:
    errors: list[str] = []
    if not AUDIT.is_file():
        print("ERROR: missing 025.1 audit document")
        return 1

    text = AUDIT.read_text(encoding="utf-8")
    vm = VM_CPP.read_text(encoding="utf-8") if VM_CPP.is_file() else ""
    cols = COLLECTIONS.read_text(encoding="utf-8") if COLLECTIONS.is_file() else ""
    native = NATIVE.read_text(encoding="utf-8") if NATIVE.is_file() else ""
    stack = STACK.read_text(encoding="utf-8") if STACK.is_file() else ""

    for path, label in (
        (VM_CPP, "src/vm/vm.cpp"),
        (COLLECTIONS, "vm_stdlib_collections.cpp"),
        (NATIVE, "vj_native_runtime.cpp"),
        (STACK, "stack.cpp"),
    ):
        if not path.is_file():
            errors.append(f"missing {label}")

    for phrase in (
        "VJLANG-LT-025.1",
        "025.2",
        "025.3",
        "025.4",
        "025.5",
        "FOUNDATION-012",
        "Closures and upvalues",
        "Collections",
        "Module caches",
        "Native handles",
        "constant_caches",
        "vj_stdlib_collections_mark_roots",
        "open_upvalues",
        "typedMapFree",
        "Leak-risk summary",
        "Caller-owned",
    ):
        if phrase not in text:
            errors.append(f"audit missing: {phrase}")

    for needle in (
        "vj_vm_collect_garbage",
        "constant_caches",
        "vj_stdlib_collections_mark_roots",
        "vj_stdlib_net_mark_roots",
        "open_upvalues",
        "vm_task_mark_future_roots",
        "returned_roots",
    ):
        if needle not in vm:
            errors.append(f"vm.cpp missing mark/retention anchor: {needle}")

    if "void vj_stdlib_collections_mark_roots" not in cols:
        errors.append("collections mark_roots missing")
    if "vj_typed_maps" not in cols:
        errors.append("collections typed map registry missing")

    if "g_native_typed_maps" not in native:
        errors.append("native typed map registry missing")
    if "g_native_closure_cells" not in native and "vj_closure_runtime_cleanup" not in native:
        errors.append("native closure retention/cleanup anchors missing")

    if "vj_stack_capture_upvalue" not in stack or "vj_stack_close_upvalues" not in stack:
        errors.append("stack upvalue capture/close missing")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ long-lived retention: closures/upvalues audited")
    print("VJ long-lived retention: collections + module caches audited")
    print("VJ long-lived retention: native handle registries anchored")
    return 0


if __name__ == "__main__":
    sys.exit(main())

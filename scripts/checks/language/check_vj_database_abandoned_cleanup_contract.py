#!/usr/bin/env python3
"""Check LT-014.5 abandoned db cleanup evidence is recorded and wired."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
TASKLIST = ROOT / "docs/plan/vj-language-foundation-long-term-tasklist-2026-07-29.md"
NATIVE_DB = ROOT / "src/runtime/vj_native_db.cpp"
NATIVE_DB_INTEROP = ROOT / "src/runtime/vj_native_db_interop.cpp"
VM_DB = ROOT / "src/vm/vm_stdlib_db.cpp"
VM_DB_INTEROP = ROOT / "src/vm/vm_stdlib_db_interop.cpp"
VM_TEST = ROOT / "tests/vm/test_vm.cpp"
FIXTURE = ROOT / "tests/misc/testDbCloseAbandoned.vj"
GATE = ROOT / "scripts/checks/language/check_vj_db_close_abandoned_vm_native.sh"


def main() -> int:
    errors: list[str] = []
    native = NATIVE_DB.read_text(encoding="utf-8")
    native_interop = NATIVE_DB_INTEROP.read_text(encoding="utf-8")
    vm = VM_DB.read_text(encoding="utf-8")
    vm_interop = VM_DB_INTEROP.read_text(encoding="utf-8")
    vm_test = VM_TEST.read_text(encoding="utf-8")
    fixture = FIXTURE.read_text(encoding="utf-8")
    tasklist = TASKLIST.read_text(encoding="utf-8")

    if "void vj_native_db_cleanup(void)" not in native_interop:
        errors.append("native db cleanup API missing")
    if "std::atexit(native_db_atexit_cleanup)" not in native:
        errors.append("native db cleanup must register atexit")
    if "void vj_stdlib_db_cleanup(void)" not in vm_interop:
        errors.append("VM db cleanup API missing")
    if "db_resources_close_at_vm_boundary" not in vm_test:
        errors.append("VM abandoned-handle unit test missing")
    if "vj_stdlib_db_active_handle_count(), 2U" not in vm_test:
        errors.append("VM unit test must cover abandoned connection+result")
    for phrase in (
        "resultFree(rows)",
        "close(conn)",
        "close is idempotent",
        "resultFree is idempotent",
        "fail closed after close",
    ):
        if phrase not in fixture:
            errors.append(f"fixture missing: {phrase}")
    if not GATE.is_file():
        errors.append(f"missing gate: {GATE}")
    if "014.5" not in tasklist:
        errors.append("tasklist missing 014.5")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ database abandoned cleanup: VM destroy and native atexit owners recorded")
    print("VJ database abandoned cleanup: close/resultFree idempotent fixture present")
    print("VJ database abandoned cleanup: VM/native matrix gate present")
    return 0


if __name__ == "__main__":
    sys.exit(main())

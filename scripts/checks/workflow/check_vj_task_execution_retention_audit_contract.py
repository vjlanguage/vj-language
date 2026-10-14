#!/usr/bin/env python3
"""Check the bounded LT-025.2 task/future/error/suspend retention audit."""

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
AUDIT = ROOT / "docs/plan/vj-language-task-execution-retention-audit-2026-07-30.md"
VM_CPP = ROOT / "src/vm/vm.cpp"
TASK_STD = ROOT / "src/vm/vm_stdlib_task.cpp"
GC_OWN = ROOT / "docs/plan/vj-language-task-gc-ownership-2026-07-29.md"
HANDLE_OWN = ROOT / "docs/plan/vj-language-task-handle-ownership-2026-07-29.md"
ERR = ROOT / "docs/plan/vj-language-task-error-contract-2026-07-29.md"
PRIOR = ROOT / "docs/plan/vj-language-long-lived-retention-audit-2026-07-30.md"


def main() -> int:
    errors: list[str] = []
    if not AUDIT.is_file():
        print("ERROR: missing 025.2 audit document")
        return 1

    text = AUDIT.read_text(encoding="utf-8")
    vm = VM_CPP.read_text(encoding="utf-8") if VM_CPP.is_file() else ""
    task = TASK_STD.read_text(encoding="utf-8") if TASK_STD.is_file() else ""

    for path, label in (
        (VM_CPP, "src/vm/vm.cpp"),
        (TASK_STD, "vm_stdlib_task.cpp"),
        (GC_OWN, "task GC ownership"),
        (HANDLE_OWN, "task handle ownership"),
        (ERR, "task error contract"),
        (PRIOR, "025.1 audit"),
    ):
        if not path.is_file():
            errors.append(f"missing {label}")

    for phrase in (
        "VJLANG-LT-025.2",
        "025.1",
        "025.3",
        "025.4",
        "025.5",
        "FOUNDATION-012",
        "Tasks and futures",
        "Errors",
        "Suspended execution state",
        "future_result_roots",
        "vm_task_mark_future_roots",
        "task.close",
        "deferred",
        "suspend checkpoints",
        "Leak-risk summary",
        "Cancel does not auto-close",
    ):
        if phrase not in text:
            errors.append(f"audit missing: {phrase}")

    for needle in (
        "vm_task_mark_future_roots",
        "future_result_roots",
        "vm_task_future_owner_release",
        "retain_error",
        "release_error",
    ):
        if needle not in vm:
            errors.append(f"vm.cpp missing retention anchor: {needle}")

    if "native_task_close" not in task and "vj_future_release" not in task:
        errors.append("vm_stdlib_task.cpp missing close/future release path")
    if "closed" not in task:
        errors.append("task handle closed flag missing")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ task retention: futures/results/errors audited")
    print("VJ task retention: suspend-checkpoint gap recorded")
    print("VJ task retention: close vs cancel boundary anchored")
    return 0


if __name__ == "__main__":
    sys.exit(main())

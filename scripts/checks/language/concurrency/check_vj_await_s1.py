#!/usr/bin/env python3
"""S1: VM await resume must be scheduled via the microtask queue."""

from __future__ import annotations

import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[4]
VM_CPP = ROOT / "src" / "vm" / "vm.cpp"
TASK_CPP = ROOT / "src" / "vm" / "vm_stdlib_task.cpp"


def main() -> int:
    vm = VM_CPP.read_text(encoding="utf-8")
    if "vm_task_await_resume_microtask" not in vm:
        print("ERROR: await resume microtask helper missing", file=sys.stderr)
        return 1
    if "vj_microtask_enqueue(vm_task_await_resume_microtask" not in vm:
        print("ERROR: await resume_cb must enqueue a microtask", file=sys.stderr)
        return 1
    if "previous_active" not in vm or "Nested fromAsyncBody" not in vm:
        print(
            "ERROR: nested fromAsyncBody must save/restore active_call",
            file=sys.stderr,
        )
        return 1

    task = TASK_CPP.read_text(encoding="utf-8")
    if "cannot nest cooperative wait inside await" not in task:
        print("ERROR: waitFor must fail closed instead of nested spin", file=sys.stderr)
        return 1

    print("PASS: VM await resume is microtask-scheduled (S1 machine check)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

#!/usr/bin/env python3
"""Verify the P3-02 VM task-boundary ownership transfer contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/design/vj-runtime-resource-handle-task-transfer-contract-2026-08-31.md"
OWNERSHIP = ROOT / "include/vj/runtime/ownership.hpp"
VM_HEADER = ROOT / "include/vj/vm.hpp"
VM_RUNTIME = ROOT / "src/vm/vm.cpp"
VM_TEST = ROOT / "tests/vm/test_vm.cpp"


def main() -> int:
    contract = CONTRACT.read_text(encoding="utf-8")
    ownership = OWNERSHIP.read_text(encoding="utf-8")
    vm_header = VM_HEADER.read_text(encoding="utf-8")
    vm_runtime = VM_RUNTIME.read_text(encoding="utf-8")
    vm_test = VM_TEST.read_text(encoding="utf-8")
    errors: list[str] = []

    required = {
        contract: (
            "worker pools, FFI contexts,\nand durable snapshots remain separate boundaries",
            "borrowed for the admission call only",
            "move-only",
            "copies the value words",
            "vm_task_bridge_queued_closure_graph_survives_gc",
            "vm_task_bridge_cancels_before_owner_pump",
            "check_vj_task_vm_native_parity.sh",
        ),
        ownership: (
            "struct VmTaskOwnership",
            "admitted_call = HandleTransfer::MoveOnly",
            "result_future = HandleTransfer::SharedRetain",
            "admitted_values_rooted_until_settlement",
        ),
        vm_header: (
            "borrowed only for this submission call",
            "roots managed values there",
            "vj::FutureGuard",
        ),
        vm_runtime: (
            "call->args.assign(args, args + arg_count)",
            "vm_track_returned_value(vm, callee)",
            "vm_task_release_roots(call)",
            "vj_executor_spawn_owned",
        ),
        vm_test: (
            "vj::FutureGuard submitted",
            "vj::FutureGuard future(std::move(submitted))",
            "vm_task_bridge_queued_closure_graph_survives_gc",
            "vm_task_bridge_cancels_before_owner_pump",
        ),
    }
    for source, phrases in required.items():
        for phrase in phrases:
            if phrase not in source:
                errors.append(f"missing task-transfer anchor: {phrase}")

    # Negative guard: this boundary must not silently turn a future into a
    # task-record owner or retain caller storage past submission.
    for forbidden in (
        "future destroys VjVMTaskCall",
        "retain caller args until future release",
        "worker thread invokes VJ closure",
    ):
        if forbidden in contract:
            errors.append(f"forbidden task ownership claim: {forbidden}")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ P3-02 task transfer: admission roots and move-only call ownership verified")
    print("VJ P3-02 task transfer: shared future observation and terminal release verified")
    print("VJ P3-02 task transfer: VM positive/negative and native parity anchors verified")
    return 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Verify the P3-02 Workflow snapshot ownership transfer contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/design/vj-runtime-resource-handle-snapshot-transfer-contract-2026-08-31.md"
OWNERSHIP = ROOT / "include/vj/runtime/ownership.hpp"
RUNTIME_HEADER = ROOT / "include/vj/workflow_runtime.hpp"
RUNTIME_VIEW = ROOT / "include/vj/workflow_runtime_view.hpp"
STATE_STORE = ROOT / "include/vj/workflow_state_store.hpp"
VM_TEST = ROOT / "tests/workflow/test_workflow_source_vm_map_compensation_snapshot.cpp"
NATIVE_TEST = ROOT / "tests/workflow/test_workflow_native_retry_source_host.cpp"
NATIVE_GATE = ROOT / "scripts/workflow/tests/control/retry/source.sh"


def main() -> int:
    sources = {
        path: path.read_text(encoding="utf-8")
        for path in (
            CONTRACT,
            OWNERSHIP,
            RUNTIME_HEADER,
            RUNTIME_VIEW,
            STATE_STORE,
            VM_TEST,
            NATIVE_TEST,
            NATIVE_GATE,
        )
    }
    required = {
        CONTRACT: (
            "Runtime/instance snapshot creation",
            "Move-only result",
            "Borrowed view",
            "Serialize output buffer",
            "State-store save",
            "too-small output",
            "buffer is rejected",
        ),
        OWNERSHIP: (
            "struct WorkflowSnapshotOwnership",
            "snapshot = HandleTransfer::MoveOnly",
            "serialized_buffer = HandleTransfer::BorrowedView",
            "restore_input = HandleTransfer::BorrowedView",
            "store_copies_serialized_payload = true",
        ),
        RUNTIME_HEADER: (
            "All allocated Workflow snapshot APIs below return one caller-owned",
            "Serialization borrows only the caller-provided output buffer",
            "does not consume or destroy it",
        ),
        RUNTIME_VIEW: (
            "WorkflowMapReduceSnapshotGuard",
            "WorkflowRetrySnapshotGuard",
            "WorkflowSnapshotOwnership::snapshot",
            "std::is_copy_constructible_v<WorkflowParallelSnapshotGuard>",
        ),
        STATE_STORE: (
            "Save borrows the snapshot while copying its serialized payload",
            "Load returns a new caller-owned snapshot",
        ),
        VM_TEST: (
            "WorkflowMapReduceSnapshotGuard moved_snapshot(std::move(snapshot))",
            "assert(!snapshot && moved_snapshot)",
            "bytes.data(), bytes.size() - 1",
            "decoded.raw()",
        ),
        NATIVE_TEST: (
            "WorkflowRetrySnapshotGuard moved_snapshot(std::move(snapshot))",
            "snapshot_bytes.data(), snapshot_bytes.size() - 1",
            "restored_snapshot.raw()",
            "state_store_save_retry_snapshot",
        ),
        NATIVE_GATE: (
            "libvj_workflow.a",
            "libvj_core.dylib",
            "libvj_application_runtime.dylib",
            "-Wl,-rpath,$VJ_ARTIFACT_ROOT/lib",
        ),
    }
    errors: list[str] = []
    for path, phrases in required.items():
        for phrase in phrases:
            if phrase not in sources[path]:
                errors.append(f"missing snapshot-transfer anchor in {path.name}: {phrase}")

    for forbidden in (
        "restore consumes and destroys the snapshot",
        "serialize retains the caller buffer",
        "snapshot guard is copyable",
    ):
        if any(forbidden in source for source in sources.values()):
            errors.append(f"forbidden snapshot-transfer claim: {forbidden}")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ P3-02 snapshot transfer: move-only snapshot owners verified")
    print("VJ P3-02 snapshot transfer: borrowed serialize/restore boundaries verified")
    print("VJ P3-02 snapshot transfer: VM/native positive and negative anchors verified")
    return 0


if __name__ == "__main__":
    sys.exit(main())

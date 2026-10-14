#!/usr/bin/env python3
"""Verify durable Workflow state, snapshots, claims, and recovery boundaries."""

from __future__ import annotations

import os
from pathlib import Path
import subprocess


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/design/vj-runtime-durable-workflow-state-contract-2026-08-31.md"
STORE_HEADER = ROOT / "include/vj/workflow_state_store.hpp"
RUNTIME_HEADER = ROOT / "include/vj/workflow_runtime.hpp"
DURABLE_HEADER = ROOT / "include/vj/workflow_durable_runtime.hpp"
STORE_RUNTIME = ROOT / "src/workflow/persistence/workflow_state_store.cpp"
DURABLE_RUNTIME = ROOT / "src/workflow/runtime/durable_runtime.cpp"
WORKFLOW_BUILD = ROOT / "build/tests/workflow.zig"
NATIVE_SNAPSHOT_GATE = ROOT / "scripts/workflow/tests/control/compensation/snapshot.sh"


def run(command: list[str], environment: dict[str, str]) -> subprocess.CompletedProcess[str]:
    if command[:2] == ["zig", "build"]:
        command = [str(ROOT / "scripts/maintenance/vj_build.sh"), *command[2:]]
    return subprocess.run(command, cwd=ROOT, env=environment, capture_output=True, text=True)


def require_success(result: subprocess.CompletedProcess[str], label: str) -> str:
    output = result.stdout + result.stderr
    if result.returncode != 0:
        raise RuntimeError(f"{label} failed (rc={result.returncode}):\n{output}")
    return output


def assert_static_contract() -> None:
    required = {
        CONTRACT: (
            "monotonic generation",
            "bounded lease",
            "fail closed",
            "idempotency boundary",
            "no raw process pointer",
            "CANCELLED",
        ),
        STORE_HEADER: (
            "vj_workflow_state_store_bind_artifact",
            "vj_workflow_state_store_save_runtime_snapshot",
            "vj_workflow_state_store_claim_runtime_snapshot",
            "vj_workflow_state_store_complete_runtime_snapshot_cancellation_claim",
            "VjWorkflowAuditRecord",
        ),
        RUNTIME_HEADER: (
            "VJ_WORKFLOW_RUNTIME_SNAPSHOT_ABI_VERSION",
            "VjWorkflowRuntimeSnapshot",
            "VjWorkflowPendingSuspension",
        ),
        DURABLE_HEADER: (
            "vj_workflow_durable_cancel_instance",
            "vj_workflow_durable_dispatch_due_timer",
            "vj_workflow_durable_dispatch_event_for_instance",
        ),
        STORE_RUNTIME: (
            "BEGIN IMMEDIATE",
            "workflow_snapshot_claims",
            "lease_expires_unix_ms",
            "sqlite3_changes",
            "append_audit_record",
            "next_generation",
        ),
        DURABLE_RUNTIME: (
            "vj_workflow_state_store_claim_runtime_snapshot",
            "vj_workflow_state_store_complete_runtime_snapshot_cancellation_claim",
            "VJ_WORKFLOW_DURABLE_REPLAY_RETRYABLE_FAILURE",
        ),
        WORKFLOW_BUILD: (
            "test_workflow_state_store",
            "test_workflow_runtime_snapshot",
            "test_workflow_durable_cancel",
        ),
        NATIVE_SNAPSHOT_GATE: (
            "application_runtime_library",
            "libvj_application_runtime.dylib",
            "workflow_native_compensation_snapshot.cpp",
        ),
    }
    for path, anchors in required.items():
        text = path.read_text(encoding="utf-8")
        missing = [anchor for anchor in anchors if anchor not in text]
        if missing:
            raise RuntimeError(f"{path} missing durable-state anchors: {missing}")


def main() -> int:
    assert_static_contract()
    environment = dict(os.environ)
    artifact_root = environment.get("VJ_ARTIFACT_ROOT", "")
    if not (Path(artifact_root) / "bin/vj").is_file():
        raise SystemExit("VJ_ARTIFACT_ROOT/bin/vj is required")

    targets = [
        ("test-workflow-state-store", "SQLite durable state store"),
        ("test-workflow-runtime-snapshot", "runtime snapshot serialization/restore"),
        ("test-workflow-state-store-idempotency-crash", "idempotency crash recovery"),
        ("test-workflow-state-store-idempotency-result", "idempotency replay result"),
        ("test-workflow-durable-cancel", "durable cancellation"),
        ("test-workflow-durable-timer-identity", "durable timer identity"),
        ("test-workflow-source-vm-compensation-snapshot", "VM compensation snapshot"),
    ]
    for target, label in targets:
        require_success(run(["zig", "build", target], environment), label)

    require_success(run(["bash", str(NATIVE_SNAPSHOT_GATE)], environment), "native compensation snapshot")
    print("vj durable workflow state/snapshot contract: PASS (artifact identity, generation/lease claims, VM/native restore, negative recovery paths)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

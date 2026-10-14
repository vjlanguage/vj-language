#!/usr/bin/env python3
"""Run the complete P0-03 exclusive-capability evidence gate."""

from __future__ import annotations

import os
from pathlib import Path
import subprocess


ROOT = Path(__file__).resolve().parents[3]
ARTIFACT_GATE = ROOT / "scripts/checks/product/vjblog/check_vjblog_native_artifact_startup.sh"
SPECIALIZED_GATES = (
    ("startup-image", ROOT / "scripts/checks/runtime/check_vj_startup_image_restore_order.py"),
    ("native-artifact-vjapp", ROOT / "scripts/checks/runtime/check_vj_native_artifact_vjapp_contract.py"),
    ("gc-resource", ROOT / "scripts/checks/runtime/check_vj_gc_resource_boundaries.py"),
    ("task-actor", ROOT / "scripts/checks/runtime/check_vj_task_actor_supervision_contract.py"),
    ("durable-workflow", ROOT / "scripts/checks/runtime/check_vj_durable_workflow_state_contract.py"),
    ("c-abi-embedding", ROOT / "scripts/checks/runtime/check_vj_c_abi_embedding_foreign_host_contract.py"),
)


def run(command: list[str], environment: dict[str, str]) -> subprocess.CompletedProcess[str]:
    return subprocess.run(command, cwd=ROOT, env=environment, capture_output=True, text=True)


def require_success(result: subprocess.CompletedProcess[str], label: str) -> str:
    output = result.stdout + result.stderr
    if result.returncode != 0:
        raise RuntimeError(f"{label} failed (rc={result.returncode}):\n{output}")
    return output


def main() -> int:
    environment = dict(os.environ)
    artifact_root = Path(environment.get("VJ_ARTIFACT_ROOT", ""))
    if not (artifact_root / "bin/vj").is_file():
        raise SystemExit("VJ_ARTIFACT_ROOT/bin/vj is required")

    for name, gate in SPECIALIZED_GATES:
        if not gate.is_file():
            raise SystemExit(f"missing {name} evidence gate: {gate}")
        require_success(
            run(["python3", str(gate)], environment),
            f"P0-03 {name} evidence gate",
        )

    if not ARTIFACT_GATE.is_file():
        raise SystemExit(f"missing real VJBlog artifact gate: {ARTIFACT_GATE}")
    require_success(
        run(["bash", str(ARTIFACT_GATE)], environment),
        "P0-03 real VJBlog native artifact evidence",
    )

    print(
        "vj P0-03 exclusive-capability evidence: PASS "
        "(six owning gates, VM/native/failure coverage, real VJBlog artifact startup)"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

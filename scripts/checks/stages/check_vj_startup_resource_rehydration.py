#!/usr/bin/env python3
"""Verify process-local task/event-loop resources are rebuilt after restore."""

from __future__ import annotations

import os
from pathlib import Path
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "tests/fixtures/startupResourceRehydrateTask.vj"


def run(command: list[str], environment: dict[str, str], cwd: Path) -> subprocess.CompletedProcess[str]:
    return subprocess.run(command, cwd=cwd, env=environment, capture_output=True, text=True)


def require_success(result: subprocess.CompletedProcess[str], label: str) -> str:
    output = result.stdout + result.stderr
    if result.returncode != 0:
        raise RuntimeError(f"{label} failed (rc={result.returncode}):\n{output}")
    return output


def main() -> int:
    artifact_root = os.environ.get("VJ_ARTIFACT_ROOT", "")
    binary = Path(artifact_root) / "bin/vj"
    if not binary.is_file() or not SOURCE.is_file():
        raise SystemExit("VJ_ARTIFACT_ROOT/bin/vj and the resource fixture are required")

    environment = dict(os.environ)
    environment["VJ_STARTUP_PREPARE_INITIALIZERS"] = "__vj_prepare"
    environment["VJ_STARTUP_STATE_GLOBALS"] = f"{SOURCE.resolve()}::preparedValue"
    with tempfile.TemporaryDirectory(prefix="vj_startup_resource_rehydrate_") as directory:
        root = Path(directory)
        image = root / "resource.vjimg"
        require_success(
            run([str(binary), "build", str(SOURCE), "--emit", "prepared-startup-image", "-o", str(image)],
                environment, root),
            "resource rehydration image build",
        )
        trace = root / "restore.jsonl"
        restore_environment = dict(environment)
        restore_environment["VJ_STARTUP_TRACE_FILE"] = str(trace)
        output = require_success(run([str(binary), "run", str(image)], restore_environment, root),
                                 "resource rehydration restore")
        if "RESTORED_TASK_RESOURCE" not in output or "source-main" in output:
            raise RuntimeError(f"resource was not rebuilt from deserialize-main:\n{output}")
        phases = [line for line in trace.read_text(encoding="utf-8").splitlines() if line]
        phase_names = [__import__("json").loads(line)["phase"] for line in phases]
        if phase_names.index("startup.state.restore") >= phase_names.index("deserialize-main"):
            raise RuntimeError(f"restore/resource order is invalid: {phase_names}")

        native = root / "native"
        require_success(run([str(binary), "build", str(SOURCE), "--emit", "exe", "-o", str(native)],
                            environment, root),
                        "native resource semantic control build")
        native_output = require_success(run([str(native)], environment, root),
                                        "native resource semantic control run")
        if "source-main" not in native_output or "RESTORED_TASK_RESOURCE" in native_output:
            raise RuntimeError(f"native source path crossed the restore-only resource hook:\n{native_output}")

    print("VJ startup resource rehydration: PASS (fresh prepared task/event-loop domain, native source control)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

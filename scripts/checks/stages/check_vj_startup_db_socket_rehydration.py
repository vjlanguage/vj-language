#!/usr/bin/env python3
"""Verify DB and socket resources are created only after startup restore."""

from __future__ import annotations

import os
from pathlib import Path
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "tests/fixtures/startupResourceRehydrateDbSocket.vj"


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
        raise SystemExit("VJ_ARTIFACT_ROOT/bin/vj and the DB/socket fixture are required")

    environment = dict(os.environ)
    environment["VJ_STARTUP_PREPARE_INITIALIZERS"] = "__vj_prepare"
    environment["VJ_STARTUP_STATE_GLOBALS"] = f"{SOURCE.resolve()}::preparedValue"
    with tempfile.TemporaryDirectory(prefix="vj_startup_db_socket_rehydrate_") as directory:
        root = Path(directory)
        image = root / "resource.vjimg"
        require_success(
            run([str(binary), "build", str(SOURCE), "--emit", "prepared-startup-image", "-o", str(image)],
                environment, root),
            "DB/socket resource image build",
        )
        trace = root / "restore.jsonl"
        restore_environment = dict(environment)
        restore_environment["VJ_STARTUP_TRACE_FILE"] = str(trace)
        output = require_success(run([str(binary), "run", str(image)], restore_environment, root),
                                 "DB/socket resource restore")
        if "RESTORED_DB_SOCKET_RESOURCES" not in output or "source-main" in output:
            raise RuntimeError(f"DB/socket resources did not rehydrate after restore:\n{output}")
        phase_names = [
            __import__("json").loads(line)["phase"]
            for line in trace.read_text(encoding="utf-8").splitlines()
            if line
        ]
        if phase_names.index("startup.state.restore") >= phase_names.index("deserialize-main"):
            raise RuntimeError(f"resource restore order is invalid: {phase_names}")

        native = root / "native"
        require_success(run([str(binary), "build", str(SOURCE), "--emit", "exe", "-o", str(native)],
                            environment, root),
                        "native DB/socket semantic control build")
        native_output = require_success(run([str(native)], environment, root),
                                        "native DB/socket semantic control run")
        if "source-main" not in native_output or "RESTORED_DB_SOCKET_RESOURCES" in native_output:
            raise RuntimeError(f"native source path crossed the restore-only resource hook:\n{native_output}")

    print("VJ startup DB/socket rehydration: PASS (post-restore SQLite/listener lifecycle, native source control)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

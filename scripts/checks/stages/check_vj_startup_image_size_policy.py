#!/usr/bin/env python3
"""Verify the startup-image total-size budget and mapping boundary."""

from __future__ import annotations

import os
from pathlib import Path
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "tests/fixtures/startupPreparedFixture.vj"
MAX_IMAGE_SIZE = 512 * 1024 * 1024


def run(command: list[str], environment: dict[str, str], cwd: Path) -> subprocess.CompletedProcess[str]:
    return subprocess.run(command, cwd=cwd, env=environment, capture_output=True, text=True)


def require_success(result: subprocess.CompletedProcess[str], label: str) -> str:
    output = result.stdout + result.stderr
    if result.returncode != 0:
        raise RuntimeError(f"{label} failed (rc={result.returncode}):\n{output}")
    return output


def require_rejected(result: subprocess.CompletedProcess[str], label: str) -> None:
    if result.returncode == 0:
        raise RuntimeError(f"{label} was accepted")


def main() -> int:
    artifact_root = os.environ.get("VJ_ARTIFACT_ROOT", "")
    binary = Path(artifact_root) / "bin/vj"
    server = Path(artifact_root) / "bin/vj-server"
    if not binary.is_file() or not server.is_file():
        raise SystemExit("VJ_ARTIFACT_ROOT/bin/vj and bin/vj-server are required")
    if not SOURCE.is_file():
        raise SystemExit(f"missing fixture: {SOURCE}")

    environment = dict(os.environ)
    environment["VJ_STARTUP_PREPARE_INITIALIZERS"] = "__vj_prepare"
    environment["VJ_STARTUP_STATE_GLOBALS"] = f"{SOURCE.resolve()}::preparedValue"
    with tempfile.TemporaryDirectory(prefix="vj_startup_size_policy_") as directory:
        root = Path(directory)
        linked = root / "linked.vjimg"
        require_success(
            run([str(binary), "build", str(SOURCE), "--emit", "startup-image", "--no-cache", "-o", str(linked)],
                environment, root),
            "linked startup-image build",
        )
        if linked.stat().st_size > MAX_IMAGE_SIZE:
            raise RuntimeError("linked image writer exceeded the total image budget")
        linked_output = require_success(run([str(server), str(linked)], environment, root),
                                        "linked startup-image VM run")
        if "source-main" not in linked_output:
            raise RuntimeError(f"linked VM control output changed:\n{linked_output}")

        prepared = root / "prepared.vjimg"
        require_success(
            run([str(binary), "build", str(SOURCE), "--emit", "prepared-startup-image", "-o", str(prepared)],
                environment, root),
            "prepared startup-image build",
        )
        if prepared.stat().st_size > MAX_IMAGE_SIZE:
            raise RuntimeError("prepared image writer exceeded the total image budget")
        prepared_output = require_success(run([str(binary), "run", str(prepared)], environment, root),
                                          "prepared startup-image restore")
        if "42" not in prepared_output or "source-main" in prepared_output:
            raise RuntimeError(f"prepared restore output changed:\n{prepared_output}")

        native = root / "native"
        require_success(run([str(binary), "build", str(SOURCE), "--emit", "exe", "-o", str(native)],
                            environment, root),
                        "native semantic control build")
        native_output = require_success(run([str(native)], environment, root), "native semantic control run")
        if "source-main" not in native_output:
            raise RuntimeError(f"native control output changed:\n{native_output}")

        oversized_linked = root / "oversized-linked.vjimg"
        with oversized_linked.open("wb") as file:
            file.truncate(MAX_IMAGE_SIZE + 1)
        require_rejected(run([str(server), str(oversized_linked)], environment, root),
                         "oversized linked image")

        oversized_prepared = root / "oversized-prepared.vjimg"
        with oversized_prepared.open("wb") as file:
            file.truncate(MAX_IMAGE_SIZE + 1)
        require_rejected(run([str(binary), "run", str(oversized_prepared)], environment, root),
                         "oversized prepared image")

    print("VJ startup-image size policy: PASS (512MiB total budget, VM/prepared/native controls, pre-load oversize rejection)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

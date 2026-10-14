#!/usr/bin/env python3
"""Verify live native resource IDs cannot enter relocatable startup state."""

from __future__ import annotations

import os
from pathlib import Path
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[3]
SAFE_SOURCE = ROOT / "tests/fixtures/startupPreparedFixture.vj"
LIVE_SOURCE = ROOT / "tests/fixtures/startupLiveResourceState.vj"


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
    if not binary.is_file() or not SAFE_SOURCE.is_file() or not LIVE_SOURCE.is_file():
        raise SystemExit("VJ binary and live-resource fixtures are required")

    environment = dict(os.environ)
    environment["VJ_STARTUP_PREPARE_INITIALIZERS"] = "__vj_prepare"
    environment["VJ_STARTUP_STATE_GLOBALS"] = f"{SAFE_SOURCE.resolve()}::preparedValue"
    with tempfile.TemporaryDirectory(prefix="vj_startup_live_resource_") as directory:
        root = Path(directory)
        safe_image = root / "safe.vjimg"
        require_success(
            run([str(binary), "build", str(SAFE_SOURCE), "--emit", "prepared-startup-image", "-o", str(safe_image)],
                environment, root),
            "safe primitive state image",
        )
        safe_output = require_success(run([str(binary), "run", str(safe_image)], environment, root),
                                      "safe primitive state restore")
        if "42" not in safe_output or "source-main" in safe_output:
            raise RuntimeError(f"safe primitive state no longer restores: {safe_output}")

        live_environment = dict(environment)
        live_environment["VJ_STARTUP_STATE_GLOBALS"] = f"{LIVE_SOURCE.resolve()}::livePool"
        rejected = run(
            [str(binary), "build", str(LIVE_SOURCE), "--emit", "prepared-startup-image",
             "-o", str(root / "live.vjimg")],
            live_environment,
            root,
        )
        if rejected.returncode == 0:
            raise RuntimeError("prepared image serialized an active database pool ID")
        rejected_output = rejected.stdout + rejected.stderr
        if "Startup preparation rejected" not in rejected_output:
            raise RuntimeError(f"live-resource rejection was not reported at preparation boundary:\n{rejected_output}")

        native = root / "native"
        require_success(run([str(binary), "build", str(LIVE_SOURCE), "--emit", "exe", "-o", str(native)],
                            live_environment, root),
                        "native live-resource source control build")
        native_output = require_success(run([str(native)], live_environment, root),
                                        "native live-resource source control run")
        if "source-main" not in native_output or "must-not-run" in native_output:
            raise RuntimeError(f"native source control crossed prepared restore hook: {native_output}")

    print("VJ startup live-resource rejection: PASS (safe primitive control, active pool rejection, native source control)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

#!/usr/bin/env python3
"""Verify the prepared-image deserialize-main entry boundary."""

from __future__ import annotations

import os
from pathlib import Path
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[3]
GOOD_SOURCE = ROOT / "tests/fixtures/startupPreparedFixture.vj"
MISSING_SOURCE = ROOT / "tests/fixtures/startupMissingDeserializeMain.vj"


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
    if not binary.is_file():
        raise SystemExit("VJ_ARTIFACT_ROOT/bin/vj is required")
    if not GOOD_SOURCE.is_file() or not MISSING_SOURCE.is_file():
        raise SystemExit("deserialize-main fixtures are required")

    environment = dict(os.environ)
    environment["VJ_STARTUP_PREPARE_INITIALIZERS"] = "__vj_prepare"
    environment["VJ_STARTUP_STATE_GLOBALS"] = f"{GOOD_SOURCE.resolve()}::preparedValue"
    with tempfile.TemporaryDirectory(prefix="vj_startup_deserialize_entry_") as directory:
        root = Path(directory)
        image = root / "good.vjimg"
        require_success(
            run([str(binary), "build", str(GOOD_SOURCE), "--emit", "prepared-startup-image", "-o", str(image)],
                environment, root),
            "prepared image with deserialize-main",
        )
        restored = require_success(run([str(binary), "run", str(image)], environment, root),
                                    "prepared image restore")
        if "42" not in restored or "source-main" in restored:
            raise RuntimeError(f"prepared image did not use deserialize-main: {restored}")

        missing_environment = dict(environment)
        missing_environment["VJ_STARTUP_STATE_GLOBALS"] = f"{MISSING_SOURCE.resolve()}::preparedValue"
        rejected = run(
            [str(binary), "build", str(MISSING_SOURCE), "--emit", "prepared-startup-image",
             "-o", str(root / "missing.vjimg")],
            missing_environment,
            root,
        )
        if rejected.returncode == 0:
            raise RuntimeError("prepared image without deserialize-main was accepted")

        native = root / "native"
        require_success(run([str(binary), "build", str(MISSING_SOURCE), "--emit", "exe", "-o", str(native)],
                            missing_environment, root),
                        "native source control without deserialize-main")
        native_output = require_success(run([str(native)], missing_environment, root),
                                        "native source control run")
        if "source-main" not in native_output:
            raise RuntimeError(f"native source control changed: {native_output}")

    print("VJ deserialize-main entry: PASS (prepared restore, missing-hook rejection, native source control)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

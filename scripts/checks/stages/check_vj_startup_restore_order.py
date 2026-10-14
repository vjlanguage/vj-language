#!/usr/bin/env python3
"""Verify the explicit prepared-image restore order."""

from __future__ import annotations

import json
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


def trace_phases(path: Path) -> list[str]:
    return [json.loads(line)["phase"] for line in path.read_text(encoding="utf-8").splitlines() if line]


def require_order(observed: list[str], expected: list[str]) -> None:
    cursor = -1
    for phase in expected:
        try:
            cursor = observed.index(phase, cursor + 1)
        except ValueError as error:
            raise RuntimeError(f"missing restore phase {phase}; observed={observed}") from error


def main() -> int:
    artifact_root = os.environ.get("VJ_ARTIFACT_ROOT", "")
    binary = Path(artifact_root) / "bin/vj"
    if not binary.is_file() or not GOOD_SOURCE.is_file() or not MISSING_SOURCE.is_file():
        raise SystemExit("VJ binary and restore-order fixtures are required")

    environment = dict(os.environ)
    environment["VJ_STARTUP_PREPARE_INITIALIZERS"] = "__vj_prepare"
    environment["VJ_STARTUP_STATE_GLOBALS"] = f"{GOOD_SOURCE.resolve()}::preparedValue"
    with tempfile.TemporaryDirectory(prefix="vj_startup_restore_order_contract_") as directory:
        root = Path(directory)
        image = root / "prepared.vjimg"
        require_success(
            run([str(binary), "build", str(GOOD_SOURCE), "--emit", "prepared-startup-image", "-o", str(image)],
                environment, root),
            "restore-order image build",
        )
        trace = root / "restore.jsonl"
        restore_environment = dict(environment)
        restore_environment["VJ_STARTUP_TRACE_FILE"] = str(trace)
        output = require_success(run([str(binary), "run", str(image)], restore_environment, root),
                                 "restore-order image run")
        if "42" not in output or "source-main" in output:
            raise RuntimeError(f"prepared output crossed the wrong entry point:\n{output}")
        phases = trace_phases(trace)
        require_order(
            phases,
            [
                "startup.restore.runtime",
                "startup.restore.module",
                "module.initialize.skipped",
                "startup.state.restore",
                "startup.restore.application",
                "startup.restore.external.begin",
                "deserialize-main",
                "startup.restore.external.end",
                "startup.restore.listener",
                "startup.restore.service",
            ],
        )
        if phases.index("startup.restore.external.end") >= phases.index("startup.restore.listener"):
            raise RuntimeError(f"listener opened before external restore ended: {phases}")

        missing_environment = dict(environment)
        missing_environment["VJ_STARTUP_STATE_GLOBALS"] = f"{MISSING_SOURCE.resolve()}::preparedValue"
        rejected = run(
            [str(binary), "build", str(MISSING_SOURCE), "--emit", "prepared-startup-image",
             "-o", str(root / "missing.vjimg")],
            missing_environment,
            root,
        )
        if rejected.returncode == 0:
            raise RuntimeError("missing deserialize-main hook was accepted")

        native = root / "native"
        require_success(run([str(binary), "build", str(GOOD_SOURCE), "--emit", "exe", "-o", str(native)],
                            environment, root),
                        "native restore-order control build")
        native_output = require_success(run([str(native)], environment, root),
                                        "native restore-order control run")
        if "source-main" not in native_output or "42" in native_output:
            raise RuntimeError(f"native control crossed prepared restore: {native_output}")

    print("VJ startup restore order: PASS (runtime/module/state/external/listener/service, missing-hook rejection, native control)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

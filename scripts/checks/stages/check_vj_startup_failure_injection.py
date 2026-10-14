#!/usr/bin/env python3
"""Verify deterministic prepared-startup failure boundaries and cleanup."""

from __future__ import annotations

import os
from pathlib import Path
import socket
import subprocess
import tempfile
from typing import Callable


ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "tests/fixtures/startupRestoreFailureInjection.vj"


def run(command: list[str], environment: dict[str, str], cwd: Path) -> subprocess.CompletedProcess[str]:
    return subprocess.run(command, cwd=cwd, env=environment, capture_output=True, text=True)


def output_of(result: subprocess.CompletedProcess[str]) -> str:
    return result.stdout + result.stderr


def require_success(result: subprocess.CompletedProcess[str], label: str) -> str:
    output = output_of(result)
    if result.returncode != 0:
        raise RuntimeError(f"{label} failed (rc={result.returncode}):\n{output}")
    return output


def trace_phases(path: Path) -> list[str]:
    import json

    return [json.loads(line)["phase"] for line in path.read_text(encoding="utf-8").splitlines() if line]


def assert_restore_failure(
    binary: Path,
    image: Path,
    root: Path,
    base_environment: dict[str, str],
    mode: str,
    port: int | None = None,
    hold_port: bool = False,
) -> None:
    def execute() -> tuple[subprocess.CompletedProcess[str], Path]:
        trace = root / f"{mode}.jsonl"
        environment = dict(base_environment)
        environment["VJ_STARTUP_FAILURE_MODE"] = mode
        environment["VJ_STARTUP_TRACE_FILE"] = str(trace)
        result = run([str(binary), "run", str(image)], environment, root)
        return result, trace

    occupant: socket.socket | None = None
    try:
        if hold_port:
            if port is None:
                raise RuntimeError(f"{mode} requires a port")
            occupant = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            occupant.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
            occupant.bind(("127.0.0.1", port))
            occupant.listen(1)

        first, first_trace = execute()
        second, second_trace = execute()
    finally:
        if occupant is not None:
            occupant.close()

    for attempt, trace in (("first", first_trace), ("second", second_trace)):
        output = output_of(first if attempt == "first" else second)
        result = first if attempt == "first" else second
        if result.returncode == 0:
            raise RuntimeError(f"{mode} {attempt} unexpectedly succeeded:\n{output}")
        if "Prepared image deserialize-main failed" not in output:
            raise RuntimeError(f"{mode} {attempt} lost the stable runner failure:\n{output}")
        phases = trace_phases(trace)
        if "startup.restore.external.begin" not in phases:
            raise RuntimeError(f"{mode} {attempt} did not reach external restore: {phases}")
        for forbidden in ("startup.restore.external.end", "startup.restore.listener", "startup.restore.service"):
            if forbidden in phases:
                raise RuntimeError(f"{mode} {attempt} crossed failed restore boundary: {phases}")

    first_signature = (first.returncode, "Prepared image deserialize-main failed" in output_of(first))
    second_signature = (second.returncode, "Prepared image deserialize-main failed" in output_of(second))
    if first_signature != second_signature:
        raise RuntimeError(f"{mode} was not deterministic: {first_signature} != {second_signature}")

    if port is not None:
        probe = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        try:
            probe.bind(("127.0.0.1", port))
        except OSError as error:
            raise RuntimeError(f"{mode} leaked port {port}: {error}") from error
        finally:
            probe.close()


def main() -> int:
    artifact_root = os.environ.get("VJ_ARTIFACT_ROOT", "")
    binary = Path(artifact_root) / "bin/vj"
    if not binary.is_file() or not SOURCE.is_file():
        raise SystemExit("VJ_ARTIFACT_ROOT/bin/vj and the failure-injection fixture are required")

    build_environment = dict(os.environ)
    build_environment["VJ_STARTUP_PREPARE_INITIALIZERS"] = "__vj_prepare"
    build_environment["VJ_STARTUP_STATE_GLOBALS"] = f"{SOURCE.resolve()}::preparedValue"
    with tempfile.TemporaryDirectory(prefix="vj_startup_failure_injection_") as directory:
        root = Path(directory)
        image = root / "failure.vjimg"
        require_success(
            run([str(binary), "build", str(SOURCE), "--emit", "prepared-startup-image", "-o", str(image)],
                build_environment, root),
            "failure-injection image build",
        )

        changed_environment = dict(build_environment)
        changed_environment["VJ_STARTUP_EXPECTED"] = "changed"
        changed_environment["VJ_STARTUP_FAILURE_MODE"] = "changed-environment"
        changed_trace = root / "changed-environment.jsonl"
        changed_environment["VJ_STARTUP_TRACE_FILE"] = str(changed_trace)
        restored = require_success(run([str(binary), "run", str(image)], changed_environment, root),
                                    "changed-environment restore")
        if "STARTUP_CHANGED_ENV_OK" not in restored or "source-main" in restored:
            raise RuntimeError(f"changed environment did not use restore entry: {restored}")
        if "startup.restore.service" not in trace_phases(changed_trace):
            raise RuntimeError("changed environment restore never completed service handoff")

        missing_db_environment = dict(build_environment)
        missing_db_environment["VJ_STARTUP_DB_URL"] = "sqlite:/path/that/does/not/exist/vj.db"
        assert_restore_failure(binary, image, root, missing_db_environment, "missing-db")
        assert_restore_failure(binary, image, root, build_environment, "unavailable-port", 39123, True)
        assert_restore_failure(binary, image, root, build_environment, "interrupted-initialization", 39124)

        native = root / "native"
        require_success(run([str(binary), "build", str(SOURCE), "--emit", "exe", "-o", str(native)],
                            build_environment, root),
                        "native failure-injection control build")
        native_environment = dict(build_environment)
        native_environment["VJ_STARTUP_FAILURE_MODE"] = "interrupted-initialization"
        native_output = require_success(run([str(native)], native_environment, root),
                                        "native failure-injection control run")
        if "source-main" not in native_output or "STARTUP_CHANGED_ENV_OK" in native_output:
            raise RuntimeError(f"native control entered restore-only code: {native_output}")

    print("VJ startup failure injection: PASS (missing DB, changed environment, unavailable port, interrupted initialization, deterministic cleanup, native control)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

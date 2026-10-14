#!/usr/bin/env python3
"""Verify startup-image semantics and the fresh-process restore order."""

from __future__ import annotations

import os
from pathlib import Path
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "tests/fixtures/startupPreparedFixture.vj"
WILDCARD_SOURCE = ROOT / "tests/fixtures/startupWildcardPrepareOnce.vj"


def run(command: list[str], environment: dict[str, str]) -> subprocess.CompletedProcess[str]:
    return subprocess.run(command, cwd=ROOT, env=environment, capture_output=True, text=True)


def phases(trace: Path) -> list[str]:
    import json

    return [json.loads(line)["phase"] for line in trace.read_text(encoding="utf-8").splitlines() if line]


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
    if not binary.is_file():
        raise SystemExit("VJ_ARTIFACT_ROOT/bin/vj is required")
    if not SOURCE.is_file():
        raise SystemExit(f"missing fixture: {SOURCE}")

    base_environment = dict(os.environ)
    base_environment["VJ_STARTUP_PREPARE_INITIALIZERS"] = "__vj_prepare"
    base_environment["VJ_STARTUP_STATE_GLOBALS"] = f"{SOURCE.resolve()}::preparedValue"
    with tempfile.TemporaryDirectory(prefix="vj_startup_restore_order_") as directory:
        root = Path(directory)
        image = root / "prepared.vjimg"
        build = run(
            [str(binary), "build", str(SOURCE), "--emit", "prepared-startup-image", "-o", str(image)],
            base_environment,
        )
        if build.returncode != 0:
            raise RuntimeError(f"prepared image build failed:\n{build.stdout}\n{build.stderr}")

        prepared_trace = root / "prepared.jsonl"
        prepared_environment = dict(base_environment)
        prepared_environment["VJ_STARTUP_TRACE_FILE"] = str(prepared_trace)
        prepared = run([str(binary), "run", str(image)], prepared_environment)
        output = prepared.stdout + prepared.stderr
        if prepared.returncode != 0 or "42" not in output or "source-main" in output:
            raise RuntimeError(f"prepared image output mismatch:\n{output}")
        prepared_phases = phases(prepared_trace)
        require_order(
            prepared_phases,
            [
                "artifact.load",
                "vm.create",
                "vm.load.module",
                "module.initialize.skipped",
                "startup.state.restore",
                "deserialize-main",
            ],
        )
        if "module.initialize" in prepared_phases or prepared_phases.count("deserialize-main") != 1:
            raise RuntimeError(f"prepared image replayed or duplicated restore phases: {prepared_phases}")

        wildcard_environment = dict(os.environ)
        wildcard_environment["VJ_STARTUP_PREPARE_INITIALIZERS"] = (
            f"{WILDCARD_SOURCE.resolve()}::__vj_prepare,*"
        )
        wildcard_environment["VJ_STARTUP_STATE_GLOBALS"] = (
            f"{WILDCARD_SOURCE.resolve()}::prepareCount"
        )
        wildcard_image = root / "wildcard-once.vjimg"
        wildcard_build = run(
            [str(binary), "build", str(WILDCARD_SOURCE), "--emit", "prepared-startup-image", "-o", str(wildcard_image)],
            wildcard_environment,
        )
        if wildcard_build.returncode != 0:
            raise RuntimeError(f"wildcard prepared image build failed:\n{wildcard_build.stdout}\n{wildcard_build.stderr}")
        wildcard_run = run([str(binary), "run", str(wildcard_image)], wildcard_environment)
        wildcard_output = wildcard_run.stdout + wildcard_run.stderr
        if wildcard_run.returncode != 0 or "\n1\n" not in f"\n{wildcard_output}\n" or "source-main" in wildcard_output:
            raise RuntimeError(f"wildcard preparation executed the hook more than once:\n{wildcard_output}")

        corrupt = root / "corrupt.vjimg"
        corrupt_bytes = bytearray(image.read_bytes())
        corrupt_bytes[-1] ^= 0x01
        corrupt.write_bytes(corrupt_bytes)
        corrupt_trace = root / "corrupt.jsonl"
        corrupt_environment = dict(base_environment)
        corrupt_environment["VJ_STARTUP_TRACE_FILE"] = str(corrupt_trace)
        rejected = run([str(binary), "run", str(corrupt)], corrupt_environment)
        rejected_phases = phases(corrupt_trace)
        if rejected.returncode == 0 or "startup.state.restore" in rejected_phases or "deserialize-main" in rejected_phases:
            raise RuntimeError(
                f"corrupt prepared image was not rejected before restore: rc={rejected.returncode} phases={rejected_phases}"
            )

        missing_policy = dict(os.environ)
        missing_policy.pop("VJ_STARTUP_PREPARE_INITIALIZERS", None)
        missing_policy.pop("VJ_STARTUP_STATE_GLOBALS", None)
        missing_policy_build = run(
            [str(binary), "build", str(SOURCE), "--emit", "prepared-startup-image", "-o", str(root / "missing-policy.vjimg")],
            missing_policy,
        )
        if missing_policy_build.returncode == 0:
            raise RuntimeError("prepared image build accepted missing explicit policy")

        native = root / "source-native"
        native_build = run(
            [str(binary), "build", str(SOURCE), "--emit", "exe", "-o", str(native)],
            base_environment,
        )
        if native_build.returncode != 0:
            raise RuntimeError(f"native fixture build failed:\n{native_build.stdout}\n{native_build.stderr}")
        native_trace = root / "native.jsonl"
        native_environment = dict(base_environment)
        native_environment["VJ_STARTUP_TRACE_FILE"] = str(native_trace)
        native_run = run([str(native)], native_environment)
        native_output = native_run.stdout + native_run.stderr
        native_phases = phases(native_trace)
        if native_run.returncode != 0 or "source-main" not in native_output or "deserialize-main" in native_phases:
            raise RuntimeError(f"native lane crossed prepared-image boundary:\n{native_output}\n{native_phases}")

    print("vj startup image restore order: PASS (v2 VM restore, corrupt-image rejection, native lane separation)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

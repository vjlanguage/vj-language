#!/usr/bin/env python3
"""Verify relocated startup images in fresh processes without source access."""

from __future__ import annotations

import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "tests/fixtures/startupLazyEntry.vj"
DEPENDENCY = ROOT / "tests/fixtures/startupLazyDependency.vj"
MAX_IMAGE_SIZE = 512 * 1024 * 1024
FORBIDDEN_PHASES = {
    "source.parse",
    "semantic.analysis",
    "ir.generate",
    "bytecode.generate",
    "module.cache.refresh",
}


def run(command: list[str], environment: dict[str, str], cwd: Path) -> subprocess.CompletedProcess[str]:
    return subprocess.run(command, cwd=cwd, env=environment, capture_output=True, text=True)


def require_success(result: subprocess.CompletedProcess[str], label: str) -> str:
    output = result.stdout + result.stderr
    if result.returncode != 0:
        raise RuntimeError(f"{label} failed (rc={result.returncode}):\n{output}")
    return output


def read_phases(path: Path) -> list[str]:
    if not path.is_file():
        raise RuntimeError(f"missing startup trace: {path}")
    return [json.loads(line)["phase"] for line in path.read_text(encoding="utf-8").splitlines() if line]


def verify_clean_restore(binary: Path, server: Path, image: Path, clean: Path,
                        expected: str, prepared: bool) -> None:
    relocated = clean / image.name
    shutil.copy2(image, relocated)
    trace = clean / ("prepared.jsonl" if prepared else "linked.jsonl")
    environment = dict(os.environ)
    environment["VJ_STARTUP_TRACE_FILE"] = str(trace)
    command = [str(binary), "run", str(relocated)] if prepared else [str(server), str(relocated)]
    label = "prepared clean-process restore" if prepared else "linked clean-process restore"
    output = require_success(run(command, environment, clean), label)
    if expected not in output or (prepared and "source-main" in output):
        raise RuntimeError(f"relocated image output mismatch:\n{output}")
    phases = read_phases(trace)
    forbidden = sorted(FORBIDDEN_PHASES.intersection(phases))
    if forbidden:
        raise RuntimeError(f"relocated image entered source/compiler phases: {forbidden}")
    if "vm.create" not in phases or "vm.load.module" not in phases:
        raise RuntimeError(f"relocated image did not reach a fresh VM: {phases}")
    if prepared and ("startup.state.restore" not in phases or "deserialize-main" not in phases):
        raise RuntimeError(f"prepared image did not restore through deserialize-main: {phases}")


def main() -> int:
    artifact_root = os.environ.get("VJ_ARTIFACT_ROOT", "")
    binary = Path(artifact_root) / "bin/vj"
    server = Path(artifact_root) / "bin/vj-server"
    if not binary.is_file() or not server.is_file():
        raise SystemExit("VJ_ARTIFACT_ROOT/bin/vj and bin/vj-server are required")
    if not SOURCE.is_file() or not DEPENDENCY.is_file():
        raise SystemExit(f"startup clean-process fixtures are required: {SOURCE}, {DEPENDENCY}")

    build_environment = dict(os.environ)
    build_environment["VJ_STARTUP_PREPARE_INITIALIZERS"] = "__vj_prepare,*"
    build_environment["VJ_STARTUP_STATE_GLOBALS"] = (
        f"{SOURCE.resolve()}::preparedValue,{DEPENDENCY.resolve()}::dependencyValueState"
    )
    with tempfile.TemporaryDirectory(prefix="vj_startup_clean_process_") as directory:
        root = Path(directory)
        builder = root / "builder"
        clean = root / "clean"
        builder.mkdir()
        clean.mkdir()
        linked = builder / "linked.vjimg"
        prepared = builder / "prepared.vjimg"
        require_success(
            run([str(binary), "build", str(SOURCE), "--emit", "startup-image", "--no-cache", "-o", str(linked)],
                build_environment, builder),
            "linked image build",
        )
        require_success(
            run([str(binary), "build", str(SOURCE), "--emit", "prepared-startup-image", "-o", str(prepared)],
                build_environment, builder),
            "prepared image build",
        )
        for image in (linked, prepared):
            if image.stat().st_size > MAX_IMAGE_SIZE:
                raise RuntimeError(f"image exceeds the total budget: {image}")
        # The clean directory contains only copied artifacts and trace outputs;
        # neither source nor dependency files are available in the launch cwd.
        verify_clean_restore(binary, server, linked, clean, "source-main", False)
        verify_clean_restore(binary, server, prepared, clean, "48", True)

    print("VJ startup-image clean process: PASS (relocated linked/prepared images, no source/compiler phases, fresh VM restore)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

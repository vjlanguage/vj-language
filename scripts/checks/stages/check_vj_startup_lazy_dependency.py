#!/usr/bin/env python3
"""Verify lazy function and dependency materialization after image restore."""

from __future__ import annotations

import json
import os
from pathlib import Path
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[3]
ENTRY = ROOT / "tests/fixtures/startupLazyEntry.vj"
DEPENDENCY = ROOT / "tests/fixtures/startupLazyDependency.vj"


def run(command: list[str], environment: dict[str, str], cwd: Path) -> subprocess.CompletedProcess[str]:
    return subprocess.run(command, cwd=cwd, env=environment, capture_output=True, text=True)


def require_success(result: subprocess.CompletedProcess[str], label: str) -> str:
    output = result.stdout + result.stderr
    if result.returncode != 0:
        raise RuntimeError(f"{label} failed (rc={result.returncode}):\n{output}")
    return output


def trace_phases(path: Path) -> list[str]:
    return [
        json.loads(line)["phase"]
        for line in path.read_text(encoding="utf-8").splitlines()
        if line
    ]


def main() -> int:
    artifact_root = os.environ.get("VJ_ARTIFACT_ROOT", "")
    binary = Path(artifact_root) / "bin/vj"
    if not binary.is_file():
        raise SystemExit("VJ_ARTIFACT_ROOT/bin/vj is required")
    if not ENTRY.is_file() or not DEPENDENCY.is_file():
        raise SystemExit("startup lazy-dependency fixtures are required")

    environment = dict(os.environ)
    environment["VJ_STARTUP_PREPARE_INITIALIZERS"] = "__vj_prepare,*"
    environment["VJ_STARTUP_STATE_GLOBALS"] = (
        f"{ENTRY.resolve()}::preparedValue,{DEPENDENCY.resolve()}::dependencyValueState"
    )
    with tempfile.TemporaryDirectory(prefix="vj_startup_lazy_dependency_") as directory:
        root = Path(directory)
        image = root / "lazy.vjimg"
        require_success(
            run(
                [
                    str(binary),
                    "build",
                    str(ENTRY),
                    "--emit",
                    "prepared-startup-image",
                    "-o",
                    str(image),
                ],
                environment,
                root,
            ),
            "prepared lazy-dependency image build",
        )

        trace = root / "restore.jsonl"
        restore_environment = dict(environment)
        restore_environment["VJ_STARTUP_TRACE_FILE"] = str(trace)
        output = require_success(
            run([str(binary), "run", str(image)], restore_environment, root),
            "prepared lazy-dependency image run",
        )
        if "48" not in output or "source-main" in output:
            raise RuntimeError(f"prepared image did not execute restored dependency path:\n{output}")

        phases = trace_phases(trace)
        module_load = phases.index("vm.load.module")
        state_restore = phases.index("startup.state.restore")
        deserialize = phases.index("deserialize-main")
        # The runtime has two valid observability labels for the same
        # contract: older traces call this lazy-bytecode materialization,
        # while the current VM-owned path records the more precise
        # vm.function.materialize label.  The acceptance boundary is when the
        # private helper is materialized, not the diagnostic spelling.
        helper_phases = [
            phase
            for phase in phases
            if (phase.startswith("lazy-bytecode.materialize.") or
                phase.startswith("vm.function.materialize."))
            and phase.endswith("::privateDependencyValue")
        ]
        vm_helper_phases = [
            phase for phase in helper_phases
            if phase.startswith("vm.function.materialize.")
        ]
        provider_helper_phases = [
            phase for phase in helper_phases
            if phase.startswith("lazy-bytecode.materialize.")
        ]
        if (len(vm_helper_phases) != 1 or len(provider_helper_phases) > 1 or
                not helper_phases):
            raise RuntimeError(f"private dependency helper was never materialized: {phases}")
        # VM publication and the bytecode provider can both report the same
        # first-use boundary. Use the VM-owned event for ordering checks and
        # reject duplicate reports from either owner.
        helper_phase = vm_helper_phases[0]
        helper_index = phases.index(helper_phase)
        if helper_index <= state_restore or helper_index >= deserialize:
            raise RuntimeError(
                "private dependency helper materialized outside deserialize-main: "
                f"{phases}"
            )
        if helper_phase in phases[module_load + 1 : state_restore + 1]:
            raise RuntimeError("private dependency helper was eagerly restored during module load")
        if any(
            (phase.startswith("lazy-bytecode.materialize.") or
             phase.startswith("vm.function.materialize.")) and
            phase.endswith("::privateDependencyValue")
            for phase in phases[: module_load + 1]
        ):
            raise RuntimeError("private dependency helper was materialized before VM module load completed")

        native = root / "lazy-native"
        native_output = require_success(
            run(
                [str(binary), "build", str(ENTRY), "--emit", "exe", "-o", str(native)],
                environment,
                ROOT,
            ),
            "native lazy-dependency build",
        )
        del native_output
        native_run = require_success(run([str(native)], environment, ROOT), "native lazy-dependency run")
        if "source-main" not in native_run:
            raise RuntimeError(f"native source control changed unexpectedly:\n{native_run}")

        corrupt = root / "lazy-corrupt.vjimg"
        corrupt_trace = root / "corrupt.jsonl"
        corrupt_bytes = bytearray(image.read_bytes())
        corrupt_bytes[-1] ^= 1
        corrupt.write_bytes(corrupt_bytes)
        corrupt_environment = dict(restore_environment)
        corrupt_environment["VJ_STARTUP_TRACE_FILE"] = str(corrupt_trace)
        rejected = run([str(binary), "run", str(corrupt)], corrupt_environment, root)
        rejected_output = rejected.stdout + rejected.stderr
        corrupt_phases = trace_phases(corrupt_trace) if corrupt_trace.is_file() else []
        if (rejected.returncode == 0 or
                any(
                    phase.startswith("vm.function.materialize.") or
                    phase.startswith("lazy-bytecode.materialize.")
                    for phase in corrupt_phases
                ) or
                "vm.load.module" in corrupt_phases):
            raise RuntimeError("corrupt lazy image reached dependency materialization")

    print("VJ startup lazy dependency: PASS (cold private helper, restored dependency call, native control, corrupt rejection)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

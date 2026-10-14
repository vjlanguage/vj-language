#!/usr/bin/env python3
"""Compare observable output for one representative VM/native workload."""

from __future__ import annotations

import os
from pathlib import Path
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[3]
FIXTURE = ROOT / "tests/fixtures/vmNativeParityWorkload.vj"


def run(command: list[str], cwd: Path) -> subprocess.CompletedProcess[str]:
    return subprocess.run(command, cwd=cwd, text=True, capture_output=True, check=False)


def vm_program_output(stdout: str) -> str:
    marker = "Phase 5: Executing in VM...\n"
    start = stdout.find(marker)
    if start < 0:
        return stdout
    start += len(marker)
    end = stdout.find("  ✓ VM execution complete", start)
    return stdout[start:] if end < 0 else stdout[start:end]


def main() -> int:
    artifact_root = os.environ.get("VJ_ARTIFACT_ROOT")
    if not artifact_root:
        raise RuntimeError("VJ_ARTIFACT_ROOT is required")
    binary = Path(artifact_root) / "bin/vj"
    if not binary.is_file():
        raise RuntimeError(f"missing binary: {binary}")

    environment = os.environ.copy()
    environment["VJ_RUN_CACHE"] = "0"
    vm = subprocess.run(
        [str(binary), "run", str(FIXTURE)], cwd=ROOT, env=environment,
        text=True, capture_output=True, check=False,
    )
    if vm.returncode != 0:
        raise RuntimeError(f"VM workload failed:\n{vm.stdout}\n{vm.stderr}")

    with tempfile.TemporaryDirectory(prefix="vj-vm-native-parity-") as directory:
        executable = Path(directory) / "vm-native-parity"
        build = run(
            [str(binary), "build", str(FIXTURE), "--emit", "exe", "-o", str(executable)],
            ROOT,
        )
        if build.returncode != 0:
            raise RuntimeError(f"native workload build failed:\n{build.stdout}\n{build.stderr}")
        native = run([str(executable)], ROOT)

    vm_output = vm_program_output(vm.stdout)
    if native.returncode != 0 or vm_output != native.stdout or vm.stderr != native.stderr:
        raise RuntimeError(
            "VM/native workload mismatch:\n"
            f"vm=({vm.returncode}, {vm_output!r}, {vm.stderr!r})\n"
            f"native=({native.returncode}, {native.stdout!r}, {native.stderr!r})"
        )

    print("verified VM/native parity for dedicated VM workload")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

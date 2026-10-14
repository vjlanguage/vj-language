#!/usr/bin/env python3
"""Verify current native/bytecode artifact semantics and the vjapp boundary."""

from __future__ import annotations

import os
from pathlib import Path
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "tests/fixtures/vmNativeParityWorkload.vj"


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
    if not SOURCE.is_file():
        raise SystemExit(f"missing fixture: {SOURCE}")

    environment = dict(os.environ)
    with tempfile.TemporaryDirectory(prefix="vj_native_artifact_contract_") as directory:
        root = Path(directory)
        clean_cwd = root / "clean-cwd"
        clean_home = root / "clean-home"
        run_cache = root / "run-cache"
        clean_cwd.mkdir()
        clean_home.mkdir()
        environment["HOME"] = str(clean_home)
        environment["VJ_RUN_CACHE_DIR"] = str(run_cache)

        build_source = root / "build-source.vj"
        build_source.write_bytes(SOURCE.read_bytes())
        bytecode = root / "app.vjbc"
        require_success(
            run([str(binary), "build", str(build_source), "--emit", "bytecode", "--no-cache", "-o", str(bytecode)], environment, clean_cwd),
            "bytecode build",
        )
        bytecode_run = require_success(run([str(binary), "run", str(bytecode)], environment, clean_cwd), "relocated bytecode run")
        if "alpha:1" not in bytecode_run or "beta:2" not in bytecode_run:
            raise RuntimeError(f"bytecode artifact did not execute the fixture:\n{bytecode_run}")
        if "Phase 1: Parsing" in bytecode_run or "Phase 2: Analyzing" in bytecode_run:
            raise RuntimeError("relocated bytecode artifact entered source compilation")

        native = root / "app-native"
        require_success(
            run([str(binary), "build", str(build_source), "--emit", "exe", "--no-cache", "-o", str(native)], environment, clean_cwd),
            "native build",
        )
        build_source.unlink()
        native_run = require_success(run([str(native)], environment, clean_cwd), "source-free native run")
        if "alpha:1" not in native_run or "beta:2" not in native_run:
            raise RuntimeError(f"native artifact did not execute the fixture:\n{native_run}")

        corrupt = root / "corrupt.vjbc"
        corrupt_bytes = bytearray(bytecode.read_bytes())
        corrupt_bytes[-1] ^= 0x01
        corrupt.write_bytes(corrupt_bytes)
        rejected = run([str(binary), "run", str(corrupt)], environment, clean_cwd)
        if rejected.returncode == 0:
            raise RuntimeError("corrupted bytecode artifact was accepted")

        unsupported_emit = run(
            [str(binary), "build", str(SOURCE), "--emit", "vjapp", "--no-cache", "-o", str(root / "app.vjapp")],
            environment,
            clean_cwd,
        )
        if unsupported_emit.returncode == 0 or "Unknown emit type" not in unsupported_emit.stderr:
            raise RuntimeError("unimplemented --emit vjapp did not fail closed")

        malformed_bundle = root / "malformed.vjapp"
        malformed_bundle.mkdir()
        (malformed_bundle / "manifest").write_text("format=vjapp-1\n", encoding="utf-8")
        malformed_start = run([str(binary), "start", str(malformed_bundle)], environment, clean_cwd)
        if malformed_start.returncode == 0 or "invalid app.vjapp manifest" not in malformed_start.stderr:
            raise RuntimeError("malformed vj start app.vjapp was not rejected")

    print("vj native artifact/vjapp contract: PASS (relocated bytecode, source-free native, malformed vjapp rejection)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

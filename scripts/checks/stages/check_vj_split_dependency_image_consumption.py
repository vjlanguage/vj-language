#!/usr/bin/env python3
"""Verify that source/lazy startup consumes a validated split dependency image."""

from __future__ import annotations

import os
from pathlib import Path
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[3]


def resolve_release_artifact() -> Path:
    environment = os.environ.copy()
    environment["VJ_ARTIFACT_CONFIGURATION"] = "ReleaseFast"
    result = subprocess.run(
        ["bash", "scripts/lib/artifacts/resolve_root.sh"],
        cwd=ROOT,
        env=environment,
        check=True,
        capture_output=True,
        text=True,
    )
    artifact_root = Path(result.stdout.strip())
    binary = artifact_root / "bin" / "vj"
    if not binary.is_file():
        raise RuntimeError(f"resolved VJ binary is missing: {binary}")
    return binary


def main() -> int:
    binary = resolve_release_artifact()
    with tempfile.TemporaryDirectory(prefix="vj-split-image-check-") as temporary:
        root = Path(temporary)
        cache_root = root / "cache"
        dependency_image = root / "dependencies.vjbc"
        base_environment = os.environ.copy()
        base_environment.update(
            {
                "VJ_RUN_CACHE_DIR": str(cache_root),
                "VJ_BYTECODE_AGGREGATE_OUTPUT": str(dependency_image),
                "VJ_RUN_USE_ADJACENT_ARTIFACT": "0",
                "VJ_RUN_LAZY_BYTECODE": "0",
            }
        )
        prepared = subprocess.run(
            [str(binary), "run", "--prepare-module-cache", "vjblog/api.vj"],
            cwd=ROOT,
            env=base_environment,
            check=False,
            capture_output=True,
            text=True,
        )
        if prepared.returncode != 0 or not dependency_image.is_file():
            raise RuntimeError(
                "dependency-image preparation failed\n"
                f"stdout:\n{prepared.stdout}\nstderr:\n{prepared.stderr}"
            )

        source_environment = base_environment.copy()
        source_environment.update(
            {
                "VJ_RUN_CACHE": "0",
                "VJ_RUN_LAZY_BYTECODE": "1",
                "VJBLOG_ROOT": str(root / "runtime"),
                "VJBLOG_PORT": "39991",
            }
        )
        source_run = subprocess.run(
            [str(binary), "run", "vjblog/api.vj"],
            cwd=ROOT,
            env=source_environment,
            check=False,
            capture_output=True,
            text=True,
        )
        combined = f"{source_run.stdout}\n{source_run.stderr}"
        expected_reuse = f"Reusing cached split dependency image: {dependency_image}"
        if expected_reuse not in combined:
            raise RuntimeError(
                "source/lazy startup did not consume the dependency image\n"
                f"stdout:\n{source_run.stdout}\nstderr:\n{source_run.stderr}"
            )
        if "Missing dependency bytecode artifact for lazy link" in combined:
            raise RuntimeError("source/lazy startup fell back to dependency compilation")
        if "VJBlog schema is not ready" not in combined:
            raise RuntimeError("consumer smoke did not reach the expected product schema boundary")

    print("VJ split dependency image consumption: PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

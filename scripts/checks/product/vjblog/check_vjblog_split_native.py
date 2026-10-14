#!/usr/bin/env python3

import os
import subprocess
import sys
import tempfile
import time
from pathlib import Path


def main() -> int:
    repo_root = Path(__file__).resolve().parents[4]
    artifact_root_value = os.environ.get("VJ_ARTIFACT_ROOT")
    if not artifact_root_value:
        print("VJ_ARTIFACT_ROOT is required", file=sys.stderr)
        return 1
    binary = Path(artifact_root_value) / "bin/vj"
    if not binary.is_file():
        print(f"missing VJ binary: {binary}", file=sys.stderr)
        return 1

    environment = os.environ.copy()
    environment["VJ_NATIVE_SPLIT_APP"] = "1"
    with tempfile.TemporaryDirectory(prefix="vjblog-split-native-") as raw:
        output = Path(raw) / "vjblog-api"
        started = time.monotonic()
        result = subprocess.run(
            [
                str(binary),
                "build",
                str(repo_root / "vjblog/api.vj"),
                "--emit",
                "exe",
                "--no-cache",
                "-o",
                str(output),
            ],
            cwd=repo_root,
            env=environment,
            check=False,
            capture_output=True,
            text=True,
            timeout=180,
        )
        if result.returncode != 0:
            print(result.stdout)
            print(result.stderr, file=sys.stderr)
            raise RuntimeError("VJBlog split-TU native build failed")
        if not output.is_file() or output.stat().st_size == 0:
            raise RuntimeError("VJBlog split-TU build did not produce a non-empty object")
        if "split TU, stdlib prebuilt" not in result.stdout:
            raise RuntimeError("split-TU build did not report the prebuilt stdlib path")
        module_line = next(
            (line.strip() for line in result.stdout.splitlines() if "Generating native IR for" in line),
            "",
        )
        elapsed = time.monotonic() - started
        print(
            "verified VJBlog split-TU native executable build: "
            f"{module_line}; elapsed={elapsed:.3f}s; object_bytes={output.stat().st_size}"
        )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

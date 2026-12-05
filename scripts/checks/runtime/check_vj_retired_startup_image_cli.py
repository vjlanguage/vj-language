#!/usr/bin/env python3
"""Verify that the selected CLI rejects retired bytecode startup-image modes."""

from __future__ import annotations

import os
from pathlib import Path
import subprocess
import sys
import tempfile


ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "tests/misc/testVmNativeParityCore.vj"


def run(binary: Path, *arguments: str) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        [str(binary), *arguments],
        cwd=ROOT,
        env=os.environ.copy(),
        capture_output=True,
        text=True,
    )


def main() -> int:
    artifact_root = os.environ.get("VJ_ARTIFACT_ROOT", "")
    binary = Path(artifact_root) / "bin/vj"
    if not binary.is_file():
        print("VJ_ARTIFACT_ROOT/bin/vj is required", file=sys.stderr)
        return 1

    with tempfile.TemporaryDirectory(prefix="vj-retired-startup-image-") as raw:
        image = Path(raw) / "retired.vjimg"
        image.write_bytes(b"")
        result = run(binary, "run", str(image))
        if result.returncode == 0 or "retired bytecode/startup images are not executable" not in result.stderr:
            print(f"retired .vjimg input contract failed:\n{result.stdout}{result.stderr}", file=sys.stderr)
            return 1

        for mode in ("startup-image", "prepared-startup-image"):
            result = run(binary, "build", str(SOURCE), "--emit", mode, "-o", str(image))
            if result.returncode == 0 or "build output must be program, executable, semantic-interface, or semantic-pack" not in result.stderr:
                print(f"retired --emit {mode} contract failed:\n{result.stdout}{result.stderr}", file=sys.stderr)
                return 1

    print("retired startup-image CLI: PASS (.vjimg input and emit modes are rejected)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

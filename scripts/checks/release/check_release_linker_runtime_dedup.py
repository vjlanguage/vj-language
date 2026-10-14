#!/usr/bin/env python3
"""Require the private linker to reuse, rather than duplicate, bundle runtime libraries."""

from __future__ import annotations

import argparse
import hashlib
import platform
import subprocess
from pathlib import Path


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def output(command: list[str]) -> str:
    completed = subprocess.run(command, text=True, capture_output=True, check=False)
    if completed.returncode != 0:
        raise SystemExit(f"release linker runtime dedup failed: {' '.join(command)}: {completed.stderr.strip()}")
    return completed.stdout


def fail(message: str) -> None:
    raise SystemExit(f"release linker runtime dedup failed: {message}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("release_stage", type=Path)
    arguments = parser.parse_args()
    stage = arguments.release_stage.resolve()
    public_lib = stage / "lib"
    linker_root = stage / "libexec" / "vj-linker"
    linker_lib = linker_root / "lib"
    if not public_lib.is_dir() or not linker_root.is_dir():
        fail(f"not a release stage: {stage}")
    for private_file in sorted(path for path in linker_lib.rglob("*") if path.is_file()):
        public_file = public_lib / private_file.name
        if public_file.is_file() and sha256(private_file) == sha256(public_file):
            fail(f"duplicate runtime {private_file.relative_to(stage)} equals {public_file.relative_to(stage)}")
    if "-linux-" in stage.name:
        if platform.system() != "Linux":
            fail("Linux release stages must be checked on Linux")
        linker = linker_root / "bin" / "ld.lld"
        if "$ORIGIN/../../../lib" not in output(["readelf", "-dW", str(linker)]):
            fail("ld.lld does not include the canonical bundle lib RUNPATH")
        for private_file in sorted(path for path in linker_lib.rglob("*.so*") if path.is_file()):
            if "$ORIGIN/../../../lib" not in output(["readelf", "-dW", str(private_file)]):
                fail(f"{private_file.relative_to(stage)} does not include the canonical bundle lib RUNPATH")
    elif "-macos-" in stage.name:
        if platform.system() != "Darwin":
            fail("macOS release stages must be checked on macOS")
        linker = linker_root / "bin" / "ld64.lld"
        if "@loader_path/../../../lib" not in output(["otool", "-l", str(linker)]):
            fail("ld64.lld does not include the canonical bundle lib rpath")
        for private_file in sorted(path for path in linker_lib.rglob("*.dylib") if path.is_file()):
            if "@loader_path/../../../lib" not in output(["otool", "-l", str(private_file)]):
                fail(f"{private_file.relative_to(stage)} does not include the canonical bundle lib rpath")
    else:
        fail(f"cannot infer target from {stage.name}")
    print(f"release linker runtime dedup passed: {stage}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

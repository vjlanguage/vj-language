#!/usr/bin/env python3
"""Reject a release stage whose stable CLI tools bypass libvj_core."""

from __future__ import annotations

import argparse
import platform
import re
import subprocess
from pathlib import Path


TOOLS = ("vj", "vjc", "vjbuild", "vjfmt", "vjdoc")
FORBIDDEN = ("llvm", "vj-linker", "net_backend", "workflow", "debug", "profiler", "observability")
LINUX_SYSTEM = {
    "libc.so.6",
    "libm.so.6",
    "libdl.so.2",
    "librt.so.1",
    "libpthread.so.0",
    "libutil.so.1",
    "libresolv.so.2",
    "ld-linux-x86-64.so.2",
    "ld-linux-aarch64.so.1",
}


def command_output(command: list[str]) -> str:
    completed = subprocess.run(command, text=True, capture_output=True, check=False)
    if completed.returncode != 0:
        raise RuntimeError(f"{' '.join(command)} failed: {completed.stderr.strip()}")
    return completed.stdout


def fail(message: str) -> None:
    raise SystemExit(f"release CLI module boundary failed: {message}")


def check_macos(tool: Path) -> None:
    dependencies = []
    for line in command_output(["otool", "-L", str(tool)]).splitlines()[1:]:
        dependency = line.strip().split(" ", 1)[0]
        if dependency:
            dependencies.append(dependency)
    if "@rpath/libvj_core.dylib" not in dependencies:
        fail(f"{tool.name} does not directly require @rpath/libvj_core.dylib")
    for dependency in dependencies:
        lowered = dependency.lower()
        if any(forbidden in lowered for forbidden in FORBIDDEN):
            fail(f"{tool.name} directly links forbidden module {dependency}")
        if dependency == "@rpath/libvj_core.dylib" or dependency.startswith("/usr/lib/") or dependency.startswith("/System/Library/"):
            continue
        fail(f"{tool.name} has undeclared non-system dependency {dependency}")


def check_linux(tool: Path) -> None:
    dynamic = command_output(["readelf", "-dW", str(tool)])
    required = re.findall(r"\(NEEDED\).*?\[([^]]+)\]", dynamic)
    runpaths = re.findall(r"\((?:RUNPATH|RPATH)\).*?\[([^]]+)\]", dynamic)
    if "libvj_core.so" not in required:
        fail(f"{tool.name} does not directly require libvj_core.so")
    if "$ORIGIN/../lib" not in runpaths:
        fail(f"{tool.name} does not use the required bundle-relative RUNPATH")
    for dependency in required:
        lowered = dependency.lower()
        if any(forbidden in lowered for forbidden in FORBIDDEN):
            fail(f"{tool.name} directly links forbidden module {dependency}")
        if dependency == "libvj_core.so" or dependency in LINUX_SYSTEM:
            continue
        fail(f"{tool.name} has undeclared non-system dependency {dependency}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("release_stage", type=Path)
    arguments = parser.parse_args()
    stage = arguments.release_stage.resolve()
    if not (stage / "bin").is_dir() or not (stage / "lib").is_dir():
        fail(f"not a release stage: {stage}")
    is_macos = "-macos-" in stage.name
    is_linux = "-linux-" in stage.name
    if not is_macos and not is_linux:
        fail(f"cannot infer target platform from {stage.name}")
    if is_macos and platform.system() != "Darwin":
        fail("macOS release stages must be checked on macOS")
    if is_linux and platform.system() != "Linux":
        fail("Linux release stages must be checked on Linux")
    for name in TOOLS:
        tool = stage / "bin" / name
        if not tool.is_file():
            fail(f"missing stable CLI tool {tool}")
        if is_macos:
            check_macos(tool)
        else:
            check_linux(tool)
    print(f"release CLI module boundary passed: {stage}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

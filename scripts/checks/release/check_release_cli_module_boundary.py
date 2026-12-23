#!/usr/bin/env python3
"""Verify that the self-contained VJ CLI has only system dependencies."""

from __future__ import annotations

import argparse
import platform
import re
import subprocess
from pathlib import Path


TOOLS = ("vj", "vjpm")
FORBIDDEN = ("llvm", "vj-linker", "net_backend", "workflow", "debug", "profiler", "observability")
LINUX_GLIBC_SYSTEM = {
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
LINUX_MUSL_SYSTEM = {
    "libc.so",
    "libc.musl-x86_64.so.1",
    "libc.musl-aarch64.so.1",
}
LINUX_MUSL_BUNDLED = {"libgcc_s.so.1"}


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
    for dependency in dependencies:
        lowered = dependency.lower()
        if any(forbidden in lowered for forbidden in FORBIDDEN):
            fail(f"{tool.name} directly links forbidden module {dependency}")
        if dependency.startswith("/usr/lib/") or dependency.startswith("/System/Library/"):
            continue
        fail(f"{tool.name} has undeclared non-system dependency {dependency}")


def check_linux(tool: Path, stage: Path, linux_system: set[str], bundled: set[str]) -> None:
    dynamic = command_output(["readelf", "-dW", str(tool)])
    required = re.findall(r"\(NEEDED\).*?\[([^]]+)\]", dynamic)
    runpaths = re.findall(r"\((?:RUNPATH|RPATH)\).*?\[([^]]+)\]", dynamic)
    runpath_entries = {entry for runpath in runpaths for entry in runpath.split(":")}
    for dependency in required:
        lowered = dependency.lower()
        if any(forbidden in lowered for forbidden in FORBIDDEN):
            fail(f"{tool.name} directly links forbidden module {dependency}")
        if dependency in linux_system:
            continue
        if dependency in bundled:
            if not (stage / "lib" / dependency).is_file():
                fail(f"{tool.name} is missing bundled runtime dependency {dependency}")
            if "$ORIGIN/../lib" not in runpath_entries:
                fail(f"{tool.name} cannot resolve bundled runtime dependency {dependency}")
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
            is_musl = "-linux-musl-" in stage.name
            linux_system = LINUX_MUSL_SYSTEM if is_musl else LINUX_GLIBC_SYSTEM
            bundled = LINUX_MUSL_BUNDLED if is_musl else set()
            check_linux(tool, stage, linux_system, bundled)
    print(f"release CLI module boundary passed: {stage}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

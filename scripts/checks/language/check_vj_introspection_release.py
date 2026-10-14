#!/usr/bin/env python3
"""Run the clean-directory introspection metadata release gates."""

from __future__ import annotations

import os
import argparse
import json
import pathlib
import subprocess
import tempfile
import time


def run(command: list[str], cwd: pathlib.Path) -> subprocess.CompletedProcess[str]:
    return subprocess.run(command, cwd=cwd, text=True, capture_output=True, check=False)


def build_and_run(vj: pathlib.Path, source: pathlib.Path, profile: str,
                  workdir: pathlib.Path) -> dict[str, object]:
    sidecar = workdir / f"{profile}.metadata.bin"
    started = time.perf_counter()
    build = run([str(vj), "build", "--debug", f"--metadata={profile}",
                 "--emit", "exe", "--metadata-sidecar", str(sidecar), str(source)], workdir)
    build_seconds = time.perf_counter() - started
    if build.returncode != 0:
        raise RuntimeError(
            f"{profile} build failed:\nstdout:\n{build.stdout}\nstderr:\n{build.stderr}"
        )
    executable = workdir / "a.out"
    if not executable.is_file() or executable.stat().st_size == 0:
        raise RuntimeError(f"{profile} build did not produce a.out")
    if not sidecar.is_file() or sidecar.stat().st_size == 0:
        raise RuntimeError(f"{profile} build did not produce a metadata sidecar")
    execution = run([str(executable)], workdir)
    if execution.returncode != 0:
        raise RuntimeError(
            f"{profile} executable failed with {execution.returncode}:\n"
            f"stdout:\n{execution.stdout}\nstderr:\n{execution.stderr}"
        )
    return {
        "profile": profile,
        "source": str(source),
        "artifactBytes": executable.stat().st_size,
        "metadataBytes": sidecar.stat().st_size,
        "buildSeconds": round(build_seconds, 6),
        "exitCode": execution.returncode,
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--vj", default=os.path.join(os.environ["VJ_ARTIFACT_ROOT"], "bin", "vj"), type=pathlib.Path)
    parser.add_argument("--workspace", default=Path(__file__).resolve().parents[3],
                        type=pathlib.Path)
    args = parser.parse_args()
    workspace = args.workspace.resolve()
    vj = args.vj if args.vj.is_absolute() else (workspace / args.vj)
    cases = [
        ("minimal", workspace / "tests/misc/testReflectMinimalRuntime.vj"),
        ("standard", workspace / "tests/misc/testReflectStandardRuntime.vj"),
    ]
    results = []
    with tempfile.TemporaryDirectory(prefix="vj-introspection-release-") as raw:
        clean = pathlib.Path(raw)
        for profile, source in cases:
            results.append(build_and_run(vj, source, profile, clean))
    print(json.dumps({"cleanHost": True, "cases": results}, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

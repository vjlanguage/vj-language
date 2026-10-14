#!/usr/bin/env python3
"""Measure typed access with minimal versus standard metadata."""

from __future__ import annotations

import os
import argparse
import json
import pathlib
import statistics
import subprocess
import tempfile
import time


def run(command: list[str], cwd: pathlib.Path) -> subprocess.CompletedProcess[str]:
    return subprocess.run(command, cwd=cwd, text=True, capture_output=True, check=False)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--vj", default=os.path.join(os.environ["VJ_ARTIFACT_ROOT"], "bin", "vj"), type=pathlib.Path)
    parser.add_argument("--workspace", default=Path(__file__).resolve().parents[2],
                        type=pathlib.Path)
    parser.add_argument("--runs", default=5, type=int)
    args = parser.parse_args()
    workspace = args.workspace.resolve()
    vj = args.vj if args.vj.is_absolute() else workspace / args.vj
    source = workspace / "tests/misc/testReflectTypedAccessBenchmark.vj"
    results = []
    with tempfile.TemporaryDirectory(prefix="vj-introspection-access-") as raw:
        clean = pathlib.Path(raw)
        for profile in ("minimal", "standard"):
            build = run([str(vj), "build", "--debug", f"--metadata={profile}",
                         "--emit", "exe", str(source)], clean)
            if build.returncode != 0:
                raise RuntimeError(f"{profile} build failed:\n{build.stdout}\n{build.stderr}")
            executable = clean / "a.out"
            samples = []
            for _ in range(max(args.runs, 1)):
                started = time.perf_counter()
                execution = run([str(executable)], clean)
                samples.append(time.perf_counter() - started)
                if execution.returncode != 0:
                    raise RuntimeError(
                        f"{profile} execution failed:\n{execution.stdout}\n{execution.stderr}"
                    )
            results.append({
                "profile": profile,
                "medianSeconds": round(statistics.median(samples), 6),
                "samples": [round(sample, 6) for sample in samples],
            })
    minimal = next(item["medianSeconds"] for item in results if item["profile"] == "minimal")
    standard = next(item["medianSeconds"] for item in results if item["profile"] == "standard")
    if standard > max(minimal * 3.0, minimal + 0.01):
        raise RuntimeError(f"standard typed-access regression: minimal={minimal}, standard={standard}")
    print(json.dumps({"typedAccess": "pass", "results": results}, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

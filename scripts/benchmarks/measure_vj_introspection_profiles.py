#!/usr/bin/env python3
"""Measure introspection metadata size and validation startup by profile."""

from __future__ import annotations

import os
import argparse
import json
from pathlib import Path
import subprocess
import tempfile
import time


PROFILES = ("minimal", "standard", "full")


def run(command: list[str], cwd: Path) -> tuple[float, subprocess.CompletedProcess[str]]:
    started = time.perf_counter()
    result = subprocess.run(command, cwd=cwd, text=True, capture_output=True, check=False)
    return time.perf_counter() - started, result


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--vj", default=os.path.join(os.environ["VJ_ARTIFACT_ROOT"], "bin", "vj"))
    parser.add_argument("--fixture", default="tests/misc/testReflectFullMetadata.vj")
    args = parser.parse_args()

    root = Path(__file__).resolve().parents[2]
    vj = str((root / args.vj).resolve())
    fixture = str((root / args.fixture).resolve())
    measurements: list[dict[str, object]] = []

    with tempfile.TemporaryDirectory(prefix="vj-introspection-profiles-") as directory:
        output_dir = Path(directory)
        for profile in PROFILES:
            artifact = output_dir / f"{profile}.vjbc"
            build_seconds, build = run(
                [vj, "build", "--debug", f"--metadata={profile}", "--emit", "bytecode",
                 fixture, "-o", str(artifact)],
                root,
            )
            if build.returncode != 0:
                print(build.stdout, end="")
                print(build.stderr, end="")
                return build.returncode

            inspect_seconds, inspect = run([vj, "inspect-metadata", str(artifact)], root)
            if inspect.returncode != 0:
                print(inspect.stdout, end="")
                print(inspect.stderr, end="")
                return inspect.returncode

            measurements.append({
                "profile": profile,
                "artifactBytes": artifact.stat().st_size,
                "buildSeconds": round(build_seconds, 6),
                "inspectSeconds": round(inspect_seconds, 6),
                "metadataInspection": inspect.stdout.strip().splitlines(),
            })

    print(json.dumps({"fixture": args.fixture, "profiles": measurements}, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

#!/usr/bin/env python3
"""Measure clean-host VJ archive startup with cold and steady cache modes."""

from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import statistics
import subprocess
import tarfile
import tempfile
import time


def run_once(bundle: Path, source: Path, home: Path, cache: Path) -> float:
    environment = {
        "HOME": str(home),
        "PATH": "/nonexistent",
        "VJ_CACHE": str(cache),
        "VJ_ZIG": "/nonexistent/zig",
        "ZIG_GLOBAL_CACHE_DIR": "/nonexistent/zig-cache",
    }
    started = time.perf_counter_ns()
    completed = subprocess.run(
        [str(bundle / "bin" / "vj"), "run", str(source)],
        cwd=source.parent,
        env=environment,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.PIPE,
        text=True,
        check=False,
    )
    elapsed_ms = (time.perf_counter_ns() - started) / 1_000_000
    if completed.returncode != 0:
        raise SystemExit(
            f"release startup command failed ({completed.returncode}): {completed.stderr.strip()}"
        )
    return elapsed_ms


def summarize(samples: list[float]) -> dict[str, float]:
    return {
        "min_ms": round(min(samples), 3),
        "median_ms": round(statistics.median(samples), 3),
        "max_ms": round(max(samples), 3),
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--archive", required=True, type=Path)
    parser.add_argument("--target", required=True)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--samples", type=int, default=5)
    arguments = parser.parse_args()
    if arguments.samples < 2:
        raise SystemExit("--samples must be at least 2")

    with tempfile.TemporaryDirectory(prefix="vj-release-startup.") as directory:
        root = Path(directory).resolve()
        with tarfile.open(arguments.archive, "r:gz") as archive:
            top_level = {Path(member.name).parts[0] for member in archive.getmembers() if member.name}
            if len(top_level) != 1:
                raise SystemExit(f"archive must contain one top-level bundle, got {sorted(top_level)}")
            for member in archive.getmembers():
                destination = (root / member.name).resolve()
                if destination != root and root not in destination.parents:
                    raise SystemExit(f"archive member escapes extraction root: {member.name}")
            archive.extractall(root)
        bundle = root / next(iter(top_level))
        source = root / "app.vj"
        source.write_text("func main() -> int {\n    return 0;\n}\n", encoding="utf-8")
        home = root / "home"
        home.mkdir()

        cold = [run_once(bundle, source, home, root / f"cold-cache-{index}")
                for index in range(arguments.samples)]
        steady_cache = root / "steady-cache"
        run_once(bundle, source, home, steady_cache)
        steady = [run_once(bundle, source, home, steady_cache)
                  for _ in range(arguments.samples)]

    arguments.output.parent.mkdir(parents=True, exist_ok=True)
    arguments.output.write_text(json.dumps({
        "target": arguments.target,
        "archive": str(arguments.archive),
        "samples": arguments.samples,
        "cold": summarize(cold),
        "steady": summarize(steady),
    }, indent=2) + "\n", encoding="utf-8")
    print(f"wrote release startup measurement: {arguments.output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

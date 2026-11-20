#!/usr/bin/env python3
"""Measure ordinary checked-artifact startup without source checking."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import platform
import subprocess
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--artifact", type=Path, required=True)
    parser.add_argument("--iterations", type=int, default=5)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument(
        "--startup-trace",
        action="store_true",
        help="enable startup phase tracing; omit for ordinary no-trace artifact-start measurement",
    )
    args = parser.parse_args()
    if args.iterations < 1:
        raise SystemExit("--iterations must be positive")
    args.binary = args.binary.resolve(strict=True)
    args.artifact = args.artifact.resolve(strict=True)
    build_info = json.loads(subprocess.run(
        [str(args.binary), "build-info"], check=True, capture_output=True, text=True,
    ).stdout)
    target_triple = build_info["buildConfiguration"]["targetTriple"]
    declared_target = os.environ.get("VJ_TARGET_TRIPLE")
    if declared_target and declared_target != target_triple:
        raise SystemExit("declared target differs from producer target identity")
    rounds = []
    for index in range(1, args.iterations + 1):
        run_dir = args.output.parent / f"round-{index:02d}"
        run_dir.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(prefix=f"vj-artifact-start-{index}-") as temporary:
            temp_root = Path(temporary)
            runtime_root = temp_root / "runtime"
            runtime_root.mkdir()
            env_file = temp_root / "shared.env"
            env_file.write_text(
                "VJ_ENV=development\n"
                f"VJBLOG_ROOT={runtime_root}\n"
                f"VJBLOG_PACKAGE_ROOT={ROOT / 'vjblog'}\n"
                "VJBLOG_JWT_ALLOW_EPHEMERAL=1\n"
                "VJBLOG_ADMIN_USERNAME=admin\n"
                "VJBLOG_ADMIN_PASSWORD=admin\n",
                encoding="utf-8",
            )
            environment = os.environ.copy()
            environment["VJ_RUN_USE_ADJACENT_ARTIFACT"] = "0"
            trace = run_dir / "startup.jsonl"
            environment.pop("VJ_STARTUP_TRACE_FILE", None)
            if args.startup_trace:
                environment["VJ_STARTUP_TRACE_FILE"] = str(trace)
            environment["VJ_ARTIFACT_ROOT"] = str(args.binary.parent.parent)
            started = time.perf_counter_ns()
            result = subprocess.run(
                [str(args.binary), "run", "--env-file", str(env_file), str(args.artifact)],
                cwd=ROOT, env=environment, text=True, capture_output=True, check=False,
            )
            elapsed_ms = (time.perf_counter_ns() - started) / 1_000_000
            if result.returncode != 0 or not result.stdout.startswith("VJBlog schema ready:"):
                raise RuntimeError(f"artifact round {index} failed: {result.returncode}\n{result.stderr}")
            records = []
            startup = None
            if args.startup_trace:
                records = [json.loads(line) for line in trace.read_text().splitlines() if line.strip()]
                startup = next(row for row in records if row.get("phase") == "startup.end")
            rounds.append({
                "round": index,
                "elapsedMs": elapsed_ms,
                "startupEndMs": startup["elapsed_ms"] if startup else None,
                "eventCount": len(records) if args.startup_trace else None,
                "stdoutSha256": hashlib.sha256(result.stdout.encode()).hexdigest(),
                "stderrSha256": hashlib.sha256(result.stderr.encode()).hexdigest(),
                "runtimeRootWasUnique": True,
            })
    report = {
        "schema": "vj.checked-artifact-startup.v1",
        "target": platform.platform(),
        "machine": platform.machine(),
        "targetTriple": target_triple,
        "binarySha256": digest(args.binary),
        "artifactSha256": digest(args.artifact),
        "command": [str(args.binary), "run", "--env-file", "<isolated.env>", str(args.artifact)],
        "cachePolicy": "unique runtime root per round; adjacent artifact disabled",
        "startupTrace": args.startup_trace,
        "nodeComparison": "not run",
        "iterations": args.iterations,
        "rounds": rounds,
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(report, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

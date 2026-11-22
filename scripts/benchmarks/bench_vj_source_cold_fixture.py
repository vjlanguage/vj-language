#!/usr/bin/env python3
"""Measure source-cold startup for an ordinary VJ entry with imports."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import platform
import shutil
import statistics
import subprocess
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DEFAULT_FIXTURE = ROOT / "vjblog/migrate.vj"


def sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def target_triple_from_artifact_path(binary_path: Path) -> str:
    parts = binary_path.parts
    target_roots = [index for index, part in enumerate(parts) if part == "targets"]
    if not target_roots:
        raise SystemExit("--binary must be inside a target-isolated zig-out/targets/<triple> root")
    target_index = target_roots[-1]
    if target_index + 1 >= len(parts):
        raise SystemExit("--binary target-isolated artifact root has no target triple")
    return parts[target_index + 1]


def startup_end(path: Path) -> dict:
    records = [json.loads(line) for line in path.read_text().splitlines() if line.strip()]
    end = next((record for record in records if record.get("phase") == "startup.end"), None)
    if not isinstance(end, dict) or not isinstance(end.get("elapsed_ms"), (int, float)):
        raise RuntimeError(f"startup.end missing from {path}")
    return {
        "eventCount": len(records),
        "startupEndMs": end["elapsed_ms"],
        "sourceParseMs": next((r.get("duration_ms") for r in records if r.get("phase") == "source.parse"), None),
        "semanticAnalysisMs": next((r.get("duration_ms") for r in records if r.get("phase") == "semantic.analysis"), None),
        "semanticPackPhases": [
            {"phase": r.get("phase"), "durationMs": r.get("duration_ms")}
            for r in records if str(r.get("phase", "")).startswith("module.semantic-pack.")
        ],
    }


def confidence95(values: list[float]) -> dict:
    mean = sum(values) / len(values)
    if len(values) == 1:
        return {"meanMs": mean, "sampleSdMs": None, "ci95Ms": None,
                "roundValuesMs": values}
    sd = statistics.stdev(values)
    # Two-sided Student t critical values for common small acquisition sizes.
    # Larger cohorts use the 30-sample critical value conservatively.
    t95 = {
        2: 12.706, 3: 4.303, 4: 3.182, 5: 2.776, 6: 2.571,
        7: 2.447, 8: 2.365, 9: 2.306, 10: 2.262, 11: 2.228,
        12: 2.201, 13: 2.179, 14: 2.160, 15: 2.145, 16: 2.131,
        17: 2.120, 18: 2.110, 19: 2.101, 20: 2.093, 21: 2.086,
        22: 2.080, 23: 2.074, 24: 2.069, 25: 2.064, 26: 2.060,
        27: 2.056, 28: 2.052, 29: 2.048, 30: 2.045,
    }.get(len(values), 2.045)
    margin = t95 * sd / (len(values) ** 0.5)
    return {"meanMs": mean, "sampleSdMs": sd,
            "ci95Ms": [mean - margin, mean + margin],
            "roundValuesMs": values}


def run_once(
    binary: Path, fixture: Path, evidence: Path, index: int, startup_trace: bool,
    package_root: Path | None = None,
) -> dict:
    package_root = (package_root or (ROOT / "vjblog")).resolve(strict=True)
    run_dir = evidence / f"round-{index:02d}"
    run_dir.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=f"vj-source-cold-{index}-") as temporary:
        temp_root = Path(temporary)
        runtime_root = temp_root / "runtime"
        home_root = temp_root / "home"
        runtime_tmp = temp_root / "tmp"
        run_cache = temp_root / "run-cache"
        for directory in (runtime_root, home_root, runtime_tmp, run_cache):
            directory.mkdir()
        env_file = temp_root / "shared.env"
        env_file.write_text(
            "VJ_ENV=development\n"
            f"VJBLOG_ROOT={runtime_root}\n"
            f"VJBLOG_PACKAGE_ROOT={ROOT / 'vjblog'}\n"
            "VJBLOG_JWT_ALLOW_EPHEMERAL=1\n"
            "VJBLOG_ADMIN_USERNAME=admin\n"
            "VJBLOG_ADMIN_PASSWORD=admin\n"
        )
        startup_file = run_dir / "startup.jsonl"
        if startup_trace and startup_file.exists():
            raise RuntimeError(f"refusing to overwrite existing startup evidence: {startup_file}")
        stdout_file = run_dir / "stdout"
        stderr_file = run_dir / "stderr"
        environment = os.environ.copy()
        for variable in tuple(environment):
            if variable.startswith(("VJ_", "VJBLOG_")):
                environment.pop(variable)
        environment["HOME"] = str(home_root)
        environment["TMPDIR"] = str(runtime_tmp)
        environment["TMP"] = str(runtime_tmp)
        environment["TEMP"] = str(runtime_tmp)
        environment["VJ_ARTIFACT_ROOT"] = str(binary.parent.parent)
        environment["VJ_RUN_CACHE_DIR"] = str(run_cache)
        environment["VJ_RUN_USE_ADJACENT_ARTIFACT"] = "0"
        environment["VJBLOG_PACKAGE_ROOT"] = str(package_root)
        # A caller's diagnostic environment must not silently change the
        # declared ordinary cohort. Each round also gets private runtime,
        # temporary and prepared-run cache roots.
        if startup_trace:
            environment["VJ_STARTUP_TRACE_FILE"] = str(startup_file)
        started = time.perf_counter_ns()
        result = subprocess.run(
            [str(binary), "run", "--env-file", str(env_file), str(fixture)],
            cwd=ROOT, env=environment, text=True, capture_output=True, check=False,
        )
        elapsed_ms = (time.perf_counter_ns() - started) / 1_000_000
        stdout_file.write_text(result.stdout)
        stderr_file.write_text(result.stderr)
        if result.returncode != 0 or not result.stdout.startswith("VJBlog schema ready:"):
            raise RuntimeError(
                f"ordinary fixture failed in round {index}: status={result.returncode}\n{result.stderr}"
            )
        return {
            "round": index,
            "elapsedMs": elapsed_ms,
            "startup": startup_end(startup_file) if startup_trace else None,
            "stdoutSha256": hashlib.sha256(result.stdout.encode()).hexdigest(),
            "stderrSha256": hashlib.sha256(result.stderr.encode()).hexdigest(),
            "runtimeRootWasUnique": True,
        }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--fixture", type=Path, default=DEFAULT_FIXTURE)
    parser.add_argument("--package-root", type=Path, default=ROOT / "vjblog")
    parser.add_argument("--iterations", type=int, default=5)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument(
        "--startup-trace",
        action="store_true",
        help="enable startup phase tracing; omit for ordinary no-trace source-cold measurement",
    )
    args = parser.parse_args()
    if args.iterations < 1:
        raise SystemExit("--iterations must be positive")
    args.binary = args.binary.resolve(strict=True)
    args.fixture = args.fixture.resolve(strict=True)
    args.package_root = args.package_root.resolve(strict=True)
    if not args.package_root.is_dir():
        raise SystemExit("--package-root must be a directory")
    fixture_path = args.fixture.relative_to(ROOT)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    binary_path = args.binary.resolve()
    target_triple = target_triple_from_artifact_path(binary_path)
    build_info = json.loads(subprocess.run(
        [str(args.binary), "build-info"], check=True, capture_output=True, text=True,
    ).stdout)
    if build_info["buildConfiguration"]["targetTriple"] != target_triple:
        raise SystemExit("producer target identity differs from its target root")
    rounds = [
        run_once(
            args.binary, args.fixture, args.output.parent, i, args.startup_trace,
            args.package_root,
        )
        for i in range(1, args.iterations + 1)
    ]
    startup_phase_summary = None
    if args.startup_trace:
        startup_phase_summary = {}
        for field in ("sourceParseMs", "semanticAnalysisMs"):
            values = [round_result["startup"][field] for round_result in rounds
                      if round_result["startup"].get(field) is not None]
            if values:
                startup_phase_summary[field] = confidence95(values)
        semantic_pack_values: dict[str, list[float]] = {}
        for round_result in rounds:
            for phase in round_result["startup"]["semanticPackPhases"]:
                name = phase.get("phase")
                duration = phase.get("durationMs")
                if name and isinstance(duration, (int, float)):
                    semantic_pack_values.setdefault(name, []).append(duration)
        startup_phase_summary["semanticPackPhases"] = {
            name: confidence95(values) for name, values in sorted(semantic_pack_values.items())
        }
    report = {
        "schema": "vj.source-cold-ordinary-fixture.v1",
        "target": platform.platform(),
        "machine": platform.machine(),
        "targetTriple": target_triple,
        "binarySha256": sha256(args.binary),
        "fixture": {"path": str(fixture_path), "sha256": sha256(args.fixture)},
        "packageRoot": str(args.package_root),
        "command": [str(args.binary), "run", "--env-file", "<isolated.env>", str(args.fixture)],
        "startupTrace": args.startup_trace,
        "cachePolicy": "adjacent checked artifacts disabled; unique runtime, temporary, home and prepared-run cache roots per round; OS file-cache state is not forcibly changed",
        "nodeComparison": "not run",
        "iterations": args.iterations,
        "elapsed": confidence95([round_result["elapsedMs"] for round_result in rounds]),
        "startup": confidence95([
            round_result["startup"]["startupEndMs"]
            for round_result in rounds if round_result["startup"] is not None
        ]) if args.startup_trace else None,
        "startupPhases": startup_phase_summary,
        "rounds": rounds,
    }
    args.output.write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps(report, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

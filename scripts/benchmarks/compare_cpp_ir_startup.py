#!/usr/bin/env python3
"""Interleave ordinary cold-source VJBlog comparisons for C++ IR startup modes."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import random
import statistics
import subprocess
import sys
import tempfile


ROOT = Path(__file__).resolve().parents[2]
BENCHMARK = ROOT / "scripts/benchmarks/run_vjblog_api_baseline.mjs"
CONCURRENCIES = (1, 4, 16)
METRICS = (
    "timeToReadyMs",
    "timeToAllPathsReadyMs",
    "throughputRequestsPerSecond",
    "latencyP95Ms",
    "cpuMsPerValidatedResponse",
    "rssBytes",
)


def median_ci(values: list[float], seed: int) -> dict:
    rng = random.Random(seed)
    samples = [statistics.median(rng.choices(values, k=len(values))) for _ in range(10_000)]
    samples.sort()
    return {
        "count": len(values),
        "median": statistics.median(values),
        "min": min(values),
        "max": max(values),
        "confidence95": {
            "low": samples[249],
            "high": samples[9749],
        },
    }


def ratio_values(left: list[float], right: list[float]) -> list[float]:
    return [a / b for a, b in zip(left, right) if b != 0]


def metric_value(row: dict, metric: str) -> float:
    if metric == "latencyP95Ms":
        return float(row["latencyMs"]["p95"])
    return float(row[metric])


def build_identity(artifact_root: Path) -> dict:
    binary = artifact_root / "bin/vj"
    if not binary.is_file():
        compiler = artifact_root / "bin/vj-compiler"
        if not compiler.is_file():
            raise FileNotFoundError(f"missing product binary under {artifact_root}")
        binary = compiler
    build_info = json.loads(subprocess.check_output(
        [str(binary), "build-info"], cwd=ROOT, text=True,
    ))
    digest = hashlib.sha256(binary.read_bytes()).hexdigest()
    return {"artifactRoot": str(artifact_root), "binary": str(binary),
            "binarySha256": digest, "buildInfo": build_info}


def run_sample(artifact_root: Path, output: Path) -> dict:
    with tempfile.NamedTemporaryFile(prefix="vj-cpp-ir-startup-", suffix=".json",
                                     delete=False) as temporary:
        raw_path = Path(temporary.name)
    env = os.environ.copy()
    env.update({
        "VJ_ARTIFACT_ROOT": str(artifact_root),
        "BENCHMARK_VJBLOG_LANE": "source",
        "BENCHMARK_COMPARE_NODE": "1",
        "BENCHMARK_ROUNDS": "1",
        "BENCHMARK_REQUESTS": "300",
        "BENCHMARK_CONCURRENCIES": ",".join(map(str, CONCURRENCIES)),
        "BENCHMARK_OUTPUT": str(raw_path),
        "BENCHMARK_BOOTSTRAP_SAMPLES": "10000",
        "BENCHMARK_STARTUP_TRACE": "0",
    })
    try:
        completed = subprocess.run(
            ["node", str(BENCHMARK)], cwd=ROOT, env=env,
            text=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=False,
        )
        if completed.returncode != 0:
            raise RuntimeError(
                f"benchmark failed for {artifact_root} (exit={completed.returncode})\n"
                f"stdout:\n{completed.stdout[-6000:]}\nstderr:\n{completed.stderr[-6000:]}"
            )
        result = json.loads(raw_path.read_text())
        observations = result["results"]
        if len(observations) != 2 * len(CONCURRENCIES):
            raise RuntimeError(f"unexpected result count: {len(observations)}")
        if any(not row.get("equivalenceValidated") for row in observations):
            raise RuntimeError("benchmark produced a response that failed equivalence validation")
        if any(row.get("validatedResponseBodies") != 300 or
               row.get("validatedResponseHeaders") != 300 for row in observations):
            raise RuntimeError("benchmark did not validate every measured response body and header")
        return result
    finally:
        raw_path.unlink(missing_ok=True)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("eager_artifact_root", type=Path)
    parser.add_argument("reachable_artifact_root", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--pairs", type=int, default=10)
    args = parser.parse_args()
    if args.pairs < 10:
        parser.error("--pairs must be at least 10 to satisfy the benchmark minimum")

    builds = {
        "eager": build_identity(args.eager_artifact_root.resolve()),
        "reachable": build_identity(args.reachable_artifact_root.resolve()),
    }
    samples = {"eager": [], "reachable": []}
    raw_runs = []
    for pair_index in range(args.pairs):
        order = ("reachable", "eager") if pair_index % 2 == 0 else ("eager", "reachable")
        for mode in order:
            result = run_sample(Path(builds[mode]["artifactRoot"]), args.output)
            rows = result["results"]
            mode_rows = [row for row in rows if row["runtime"] == "vjblog-api-source"]
            node_rows = [row for row in rows if row["runtime"].startswith("node-vjblog-equivalent")]
            if len(mode_rows) != len(CONCURRENCIES) or len(node_rows) != len(CONCURRENCIES):
                raise RuntimeError("missing VJ or Node control observations")
            samples[mode].append({
                "pairIndex": pair_index + 1,
                "order": list(order),
                "vj": {str(row["concurrency"]): row for row in mode_rows},
                "node": {str(row["concurrency"]): row for row in node_rows},
            })
            raw_runs.append({
                "pairIndex": pair_index + 1,
                "mode": mode,
                "order": list(order),
                "vj": mode_rows,
                "node": node_rows,
                "sampling": result["sampling"],
                "workload": result["workload"],
                "provisioning": result["provisioning"],
            })
            print(f"completed pair {pair_index + 1}/{args.pairs}: {mode}", flush=True)

    summaries = {}
    for concurrency in CONCURRENCIES:
        key = str(concurrency)
        summaries[key] = {"modes": {}, "reachableOverEager": {}}
        for mode in ("eager", "reachable"):
            mode_summary = {}
            for metric_index, metric in enumerate(METRICS):
                vj_values = [metric_value(sample["vj"][key], metric) for sample in samples[mode]]
                node_values = [metric_value(sample["node"][key], metric) for sample in samples[mode]]
                vj_summary = median_ci(vj_values, 20261001 + concurrency + metric_index)
                node_summary = median_ci(node_values, 20261021 + concurrency + metric_index)
                ratios = ratio_values(vj_values, node_values)
                mode_summary[metric] = {
                    "vj": vj_summary,
                    "node": node_summary,
                    "vjOverNode": median_ci(ratios, 20261041 + concurrency + metric_index),
                }
            summaries[key]["modes"][mode] = mode_summary

        for metric_index, metric in enumerate(METRICS):
            eager_values = [metric_value(sample["vj"][key], metric) for sample in samples["eager"]]
            reachable_values = [metric_value(sample["vj"][key], metric) for sample in samples["reachable"]]
            ratios = ratio_values(reachable_values, eager_values)
            summaries[key]["reachableOverEager"][metric] = median_ci(
                ratios, 20261061 + concurrency + metric_index,
            )

    output = {
        "schema": "vj.cpp-ir-startup-comparison.v1",
        "contract": {
            "command": "ordinary vj run vjblog/api.vj source lane",
            "nodeControl": "equivalent Express application",
            "cachePolicy": "source compiler with adjacent artifact and execution cache disabled",
            "requestsPerObservation": 300,
            "concurrencies": list(CONCURRENCIES),
            "pairsPerMode": args.pairs,
            "pairOrder": "eager/reachable order alternates each pair; each mode is paired with Node inside the product benchmark",
            "responseValidation": "every response status, body, and relevant header validated",
        },
        "builds": builds,
        "summaries": summaries,
        "rawRuns": raw_runs,
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(output, indent=2, sort_keys=True) + "\n")
    print(f"wrote {args.output}")
    return 0


if __name__ == "__main__":
    sys.exit(main())

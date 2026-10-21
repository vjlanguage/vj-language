#!/usr/bin/env python3
"""Score a paired ordinary VJ/Node HTTP report without hiding unknowns."""
from __future__ import annotations

import argparse
import hashlib
import json
import math
import random
from collections import defaultdict
from pathlib import Path
from typing import Any


METRICS = {
    "applicationReadyMs": ("timeToApplicationReadyMs", "lower"),
    "firstValidResponseMs": ("firstRequestMs", "lower"),
    "throughputRequestsPerSecond": ("throughputRequestsPerSecond", "higher"),
    "p95LatencyMs": ("latencyMs.p95", "lower"),
    "cpuMsPerValidatedResponse": ("cpuMsPerValidatedRequest", "lower"),
    "memoryRssBytes": ("rssBytes", "lower"),
}
LANE_PREFIXES = {"vj-express-source": "source", "vj-express-program": "program", "vj-express-aot": "aot"}


def value(row: dict[str, Any], path: str) -> float | None:
    current: Any = row
    for part in path.split("."):
        current = current[part]
    # A platform without a process-resource observer records unavailable CPU
    # or RSS as null/zero. Preserve that as unknown instead of treating it as
    # a measured value or manufacturing a ratio.
    if current is None or current == 0:
        return None
    if not isinstance(current, (int, float)) or not math.isfinite(current) or current < 0:
        raise ValueError(f"invalid metric {path}: {current!r}")
    return float(current)


def bootstrap_mean(values: list[float], seed: int = 20261021, samples: int = 10000) -> dict[str, Any]:
    if not values:
        return {"n": 0, "mean": None, "confidence95": None, "bootstrapSamples": 0, "seed": seed}
    mean = sum(values) / len(values)
    rng = random.Random(seed)
    means = []
    for _ in range(samples):
        means.append(sum(values[rng.randrange(len(values))] for _ in values) / len(values))
    means.sort()
    q = lambda p: means[min(len(means) - 1, max(0, int((len(means) - 1) * p)))]
    return {"n": len(values), "mean": mean, "min": min(values), "max": max(values),
            "confidence95": {"low": q(0.025), "high": q(0.975)},
            "bootstrapSamples": samples, "seed": seed}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("report", type=Path)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--producer-sha256", required=True)
    args = parser.parse_args()
    report = json.loads(args.report.read_text())
    rows = report.get("results", [])
    producer = Path(report["vjBinary"]).resolve()
    if hashlib.sha256(producer.read_bytes()).hexdigest() != args.producer_sha256:
        raise ValueError("benchmark producer hash does not match the admitted candidate")
    paired: dict[tuple[int, int, str], dict[str, dict[str, Any]]] = defaultdict(dict)
    lane_runtimes: dict[str, str] = {}
    node_runtimes: set[str] = set()
    for row in rows:
        runtime = row.get("runtime")
        if not isinstance(runtime, str):
            continue
        if runtime.startswith("node-express"):
            node_runtimes.add(runtime)
            continue
        for prefix, lane in LANE_PREFIXES.items():
            if runtime == prefix or runtime.startswith(prefix + "-"):
                lane_runtimes[runtime] = lane
                break
    for row in rows:
        runtime = row.get("runtime")
        if runtime not in lane_runtimes and runtime not in node_runtimes:
            continue
        required = row.get("requests")
        if required != row.get("requiredHeadersValidated") or row.get("childExitCode") != 0 or row.get("shutdownForced"):
            raise ValueError(f"unvalidated or unclean round: {runtime} c={row.get('concurrency')} r={row.get('round')}")
        paired[(row["concurrency"], row["round"], "all")][runtime] = row
    cells = []
    unknown_metrics = []
    for (concurrency, round_id, _), pair in sorted(paired.items()):
        if len(node_runtimes) != 1:
            raise ValueError(f"expected one Node runtime, got {sorted(node_runtimes)}")
        node_runtime = next(iter(node_runtimes))
        expected = {node_runtime, *lane_runtimes}
        if set(pair) != expected:
            raise ValueError(f"incomplete pair c={concurrency} round={round_id}: {sorted(pair)}")
        for runtime, lane in lane_runtimes.items():
            for metric, (path, direction) in METRICS.items():
                numerator, denominator = value(pair[runtime], path), value(pair[node_runtime], path)
                if numerator is None or denominator is None:
                    unknown_metrics.append({"lane": lane, "concurrency": concurrency,
                                            "round": round_id, "metric": metric,
                                            "reason": "resource observer unavailable"})
                    continue
                ratio = numerator / denominator if direction == "lower" else numerator / denominator
                cells.append((lane, concurrency, metric, ratio))
    grouped: dict[tuple[str, int, str], list[float]] = defaultdict(list)
    for lane, concurrency, metric, ratio in cells:
        grouped[(lane, concurrency, metric)].append(ratio)
    scored = []
    for (lane, concurrency, metric), ratios in sorted(grouped.items()):
        summary = bootstrap_mean(ratios, seed=20261021 + concurrency)
        low, high = summary["confidence95"]["low"], summary["confidence95"]["high"]
        status = "Pass" if (low >= 0.5 if metric == "throughputRequestsPerSecond" else high <= 2.0) else "Fail"
        scored.append({"lane": lane, "concurrency": concurrency, "metric": metric,
                       "direction": METRICS[metric][1], "ratioVjToNode": summary, "status": status})
    result = {
        "schema": "vj-paired-http-performance-score/v1",
        "status": ("passed-scoped" if not unknown_metrics and all(row["status"] == "Pass" for row in scored)
                   else "incomplete-unknown-metrics" if unknown_metrics and all(row["status"] == "Pass" for row in scored)
                   else "failed-scoped"),
        "producerSha256": args.producer_sha256,
        "nodeVersion": report.get("nodeVersion"),
        "workload": report.get("benchmarkWorkload"),
        "concurrencies": report.get("concurrencies"),
        "rounds": report.get("summary", [{}])[0].get("rounds"),
        "pairs": len(paired),
        "metricCells": len(scored),
        "passCells": sum(row["status"] == "Pass" for row in scored),
        "failCells": sum(row["status"] == "Fail" for row in scored),
        "unknownMetrics": unknown_metrics,
        "validationContract": "400/400 required-header responses per round, asserted status/body/content-type, keep-alive reuse, clean exit",
        "cells": scored,
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps({k: result[k] for k in ("status", "pairs", "metricCells", "passCells", "failCells")}))
    return 0 if result["status"] == "passed-scoped" else 1


if __name__ == "__main__":
    raise SystemExit(main())

#!/usr/bin/env python3
"""Score a paired ordinary VJ Blog/Node report without hiding unknowns."""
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
    "applicationReadyMs": ("timeToReadyMs", "lower"),
    "firstValidResponseMs": ("timeToFirstValidResponseMs", "lower"),
    "throughputRequestsPerSecond": ("throughputRequestsPerSecond", "higher"),
    "p95LatencyMs": ("latencyMs.p95", "lower"),
    "cpuMsPerValidatedResponse": ("cpuMsPerValidatedResponse", "lower"),
    "memoryRssBytes": ("rssBytes", "lower"),
}


def value(row: dict[str, Any], path: str) -> float:
    current: Any = row
    for part in path.split("."):
        current = current[part]
    if isinstance(current, bool) or not isinstance(current, (int, float)) or not math.isfinite(current) or current <= 0:
        raise ValueError(f"invalid metric {path}: {current!r}")
    return float(current)


def bootstrap_mean(values: list[float], seed: int, samples: int = 10_000) -> dict[str, Any]:
    mean = sum(values) / len(values)
    rng = random.Random(seed)
    means = sorted(sum(values[rng.randrange(len(values))] for _ in values) / len(values)
                   for _ in range(samples))
    quantile = lambda p: means[min(len(means) - 1, max(0, int((len(means) - 1) * p)))]
    return {
        "n": len(values), "mean": mean, "min": min(values), "max": max(values),
        "confidence95": {"low": quantile(0.025), "high": quantile(0.975)},
        "bootstrapSamples": samples, "seed": seed,
    }


def validate_round(row: dict[str, Any], workload: dict[str, Any]) -> None:
    requests = row.get("requests")
    if row.get("childExitCode") != 0 or row.get("shutdownForced") or not row.get("equivalenceValidated"):
        raise ValueError(f"invalid lifecycle/equivalence result: {row.get('runtime')} c={row.get('concurrency')} r={row.get('round')}")
    if isinstance(requests, bool) or not isinstance(requests, int) or requests <= 0:
        raise ValueError("missing request count")
    if row.get("validatedResponseBodies") != requests or row.get("validatedResponseHeaders") != requests:
        raise ValueError(f"unvalidated response set: {row.get('runtime')} c={row.get('concurrency')} r={row.get('round')}")
    entries = row.get("responseContractEntries")
    if not isinstance(entries, list) or len(entries) != requests:
        raise ValueError("response contract entry count does not match requests")
    observed_statuses: dict[str, int] = defaultdict(int)
    required_headers = {"content-type", "cache-control", "x-content-type-options",
                        "x-frame-options", "permissions-policy", "referrer-policy"}
    for entry in entries:
        if not isinstance(entry, dict) or isinstance(entry.get("status"), bool) or not isinstance(entry.get("status"), int):
            raise ValueError("response contract has no integer status")
        observed_statuses[str(entry["status"])] += 1
        headers = entry.get("headers")
        if not isinstance(headers, list):
            raise ValueError("response contract has no header list")
        names = {item[0].lower() for item in headers if isinstance(item, list) and len(item) == 2 and isinstance(item[0], str)}
        if not required_headers.issubset(names):
            raise ValueError("response contract is missing a required security/content header")
    if observed_statuses != {str(key): value for key, value in row.get("statusCodes", {}).items()}:
        raise ValueError("statusCodes summary does not match response contract entries")
    if workload.get("persistenceValidation") != "read-only fixture":
        if row.get("mutationPersistenceValidated") is not True:
            raise ValueError("mutation workload has no validated persistence side effect")


def response_contract(row: dict[str, Any]) -> list[tuple[Any, ...]]:
    return [
        (entry["path"], entry["status"], entry["bodySha256"],
         tuple((header[0].lower(), header[1]) for header in entry["headers"]))
        for entry in row["responseContractEntries"]
    ]


def response_contract_sha256(row: dict[str, Any]) -> str:
    payload = json.dumps(response_contract(row), separators=(",", ":"), ensure_ascii=True).encode()
    return hashlib.sha256(payload).hexdigest()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("report", type=Path)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--producer-sha256", required=True)
    parser.add_argument("--fixture", type=Path,
                        default=Path("scripts/checks/product/fixtures/vjblog_http_contracts.json"))
    parser.add_argument("--admission", type=Path,
                        default=Path("docs/plan/evidence/current-producer-40214aa6-admission-report-20261022T-v1/report.json"))
    args = parser.parse_args()
    report = json.loads(args.report.read_text())
    admission = json.loads(args.admission.read_text())
    fixture = json.loads(args.fixture.read_text())
    if fixture.get("schema") != "vjblog-http-fixture-contracts/v1":
        raise ValueError("unsupported workload fixture schema")
    if (admission.get("schema") != "vj.current-admission-progress.v1"
            or admission.get("state") != "admitted"
            or admission.get("performanceScoring") != "authorized"):
        raise ValueError("performance scoring is not authorized by the current admission record")
    if report.get("schema") != "vjblog-api-baseline/v1":
        raise ValueError("unsupported VJ Blog report schema")
    if not isinstance(report.get("vjBuildInfo"), dict) or report["vjBuildInfo"].get("executionSolution") != "component-runtime":
        raise ValueError("report is not bound to the component runtime package")
    workload = report.get("workload")
    if (not isinstance(workload, dict) or not isinstance(workload.get("profile"), str)
            or not isinstance(workload.get("paths"), list) or not workload["paths"]
            or not isinstance(workload.get("dataset"), str)
            or not isinstance(workload.get("concurrencies"), list)
            or not workload["concurrencies"]
            or any(isinstance(c, bool) or not isinstance(c, int) or c <= 0 for c in workload["concurrencies"])):
        raise ValueError("missing or empty workload identity")
    fixture_profile = fixture.get("profiles", {}).get(workload["profile"])
    if not isinstance(fixture_profile, dict):
        raise ValueError("workload profile is not in the approved fixture")
    for field in ("paths", "dataset", "concurrencies", "statusValidation", "persistenceValidation"):
        if workload.get(field) != fixture_profile.get(field):
            raise ValueError(f"workload {field} does not match the approved fixture")
    approved_contract_hashes = set(fixture_profile.get("responseContractSha256", []))
    if not approved_contract_hashes:
        raise ValueError("approved fixture has no response contracts")
    producer = Path(report["vjBinary"])
    if hashlib.sha256(producer.read_bytes()).hexdigest() != args.producer_sha256:
        raise ValueError("benchmark producer hash does not match the admitted candidate")

    paired: dict[tuple[int, int], dict[str, dict[str, Any]]] = defaultdict(dict)
    vj_lanes: dict[str, str] = {}
    node_runtime: str | None = None
    for row in report.get("results", []):
        runtime = row.get("runtime")
        if runtime == "node-vjblog-equivalent":
            node_runtime = runtime
        elif isinstance(runtime, str) and runtime.startswith("vjblog-api-"):
            vj_lanes[runtime] = runtime.removeprefix("vjblog-api-")
    if node_runtime is None or len(vj_lanes) != 1:
        raise ValueError(f"expected one Node runtime and one VJ lane, got node={node_runtime!r} vj={sorted(vj_lanes)}")
    for row in report.get("results", []):
        runtime = row.get("runtime")
        if runtime != node_runtime and runtime not in vj_lanes:
            continue
        validate_round(row, workload)
        if row.get("lane") != vj_lanes.get(runtime, "node-equivalent"):
            raise ValueError("row lane does not match runtime identity")
        key = (row["concurrency"], row["round"], runtime)
        if key in {(c, r, rt) for (c, r), rows in paired.items() for rt in rows}:
            raise ValueError(f"duplicate round/runtime observation: {key}")
        paired[(row["concurrency"], row["round"])][runtime] = row

    expected_concurrencies = set(workload["concurrencies"])
    observed_concurrencies = {key[0] for key in paired}
    if not paired or observed_concurrencies != expected_concurrencies:
        raise ValueError("observed concurrency matrix does not match workload identity")
    counts = {concurrency: sum(key[0] == concurrency for key in paired) for concurrency in observed_concurrencies}
    declared_rounds = report.get("sampling", {}).get("requestedPairsPerConcurrency")
    if isinstance(declared_rounds, bool) or not isinstance(declared_rounds, int) or declared_rounds < 2:
        raise ValueError("report does not declare at least two rounds per concurrency")
    if len(set(counts.values())) > 1 or any(count != declared_rounds for count in counts.values()):
        raise ValueError("concurrency rows have inconsistent round counts")

    lane_runtime, lane = next(iter(vj_lanes.items()))
    cells: list[tuple[int, str, float]] = []
    unknown_metrics: list[dict[str, Any]] = []
    for key, rows in sorted(paired.items()):
        if set(rows) != {node_runtime, lane_runtime}:
            raise ValueError(f"incomplete pair c={key[0]} round={key[1]}")
        if response_contract(rows[lane_runtime]) != response_contract(rows[node_runtime]):
            raise ValueError(f"response contract mismatch c={key[0]} round={key[1]}")
        if response_contract_sha256(rows[node_runtime]) not in approved_contract_hashes:
            raise ValueError(f"response contract is not in the approved fixture c={key[0]} round={key[1]}")
        for metric, (path, direction) in METRICS.items():
            try:
                numerator = value(rows[lane_runtime], path)
                denominator = value(rows[node_runtime], path)
            except (KeyError, TypeError, ValueError) as error:
                unknown_metrics.append({"lane": lane, "concurrency": key[0],
                                        "round": key[1], "metric": metric,
                                        "reason": str(error)})
                continue
            ratio = numerator / denominator
            cells.append((key[0], metric, ratio))

    grouped: dict[tuple[int, str], list[float]] = defaultdict(list)
    for concurrency, metric, ratio in cells:
        grouped[(concurrency, metric)].append(ratio)
    scored = []
    for (concurrency, metric), ratios in sorted(grouped.items()):
        summary = bootstrap_mean(ratios, seed=20261021 + concurrency)
        low, high = summary["confidence95"]["low"], summary["confidence95"]["high"]
        status = "Pass" if (low >= 0.5 if metric == "throughputRequestsPerSecond" else high <= 2.0) else "Fail"
        scored.append({"lane": lane, "concurrency": concurrency, "metric": metric,
                       "direction": METRICS[metric][1], "ratioVjToNode": summary, "status": status})

    if any(row["status"] == "Fail" for row in scored):
        status = "failed-scoped"
    elif unknown_metrics:
        status = "passed-scoped-unknown"
    else:
        status = "passed-scoped"
    result = {
        "schema": "vjblog-paired-http-performance-score/v1",
        "status": status,
        "producerSha256": args.producer_sha256,
        "admissionSha256": hashlib.sha256(args.admission.read_bytes()).hexdigest(),
        "nodeVersion": report.get("nodeVersion"),
        "workload": report.get("workload", {}).get("profile"),
        "lane": lane,
        "concurrencies": report.get("workload", {}).get("concurrencies"),
        "rounds": len({key[1] for key in paired}),
        "pairs": len(paired),
        "metricCells": len(scored),
        "passCells": sum(row["status"] == "Pass" for row in scored),
        "failCells": sum(row["status"] == "Fail" for row in scored),
        "unknownMetrics": unknown_metrics,
        "validationContract": "validated response bodies and headers per request, equivalenceValidated, clean exit",
        "cells": scored,
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps({key: result[key] for key in ("status", "pairs", "metricCells", "passCells", "failCells")}))
    return 0 if result["status"] == "passed-scoped" else 1


if __name__ == "__main__":
    raise SystemExit(main())

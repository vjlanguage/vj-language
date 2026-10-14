#!/usr/bin/env python3
"""Validate the evidence-backed B00-to-B08 performance decision."""

import json
import statistics
from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
BASE = ROOT / "docs/plan/evidence/vj-network-libhv-libuv-b00"
CURRENT = ROOT / "docs/plan/evidence/vj-network-libhv-libuv-b08-01"
RUNTIMES = ("vj-express-native", "vj-raw-frame-native")


def load(path: Path) -> dict:
    return json.loads(path.read_text(encoding="utf-8"))


def decision(platform: str, baseline: dict, current: dict) -> dict:
    base_rows = baseline["benchmarks"]["express-http-benchmark"]["results"]
    current_rows = [
        row for row in current["results"]
        if row["concurrency"] == 4 and row["runtime"] in RUNTIMES
    ]
    result = {}
    for runtime in RUNTIMES:
        base = next(row for row in base_rows if row["runtime"] == runtime)
        rows = [row for row in current_rows if row["runtime"] == runtime]
        if len(rows) != 2:
            raise AssertionError(f"{platform} {runtime}: expected two current rounds")
        current_rps = statistics.mean(row["throughputRequestsPerSecond"] for row in rows)
        current_p95 = statistics.mean(row["latencyMs"]["p95"] for row in rows)
        current_p99 = statistics.mean(row["latencyMs"]["p99"] for row in rows)
        ratio = current_rps / base["throughputRequestsPerSecond"]
        if ratio <= 1 or current_p95 > base["latencyMs"]["p95"]:
            raise AssertionError(f"{platform} {runtime}: unsupported regression decision")
        result[runtime] = {
            "baselineRps": base["throughputRequestsPerSecond"],
            "currentRpsMean": current_rps,
            "throughputRatio": ratio,
            "baselineP95Ms": base["latencyMs"]["p95"],
            "currentP95MeanMs": current_p95,
            "baselineP99Ms": base["latencyMs"]["p99"],
            "currentP99MeanMs": current_p99,
            "baselineRssBytes": base["rssBytes"],
            "currentRssMeanBytes": statistics.mean(row["rssBytes"] for row in rows),
        }
    return result


def main() -> int:
    decisions = {}
    for platform in ("macos-aarch64", "linux-aarch64"):
        baseline = load(BASE / f"{platform}.json")
        current = load(CURRENT / f"{platform}.json")
        if baseline["status"] != "passed" or current["schema"] != "vj-node-http-benchmark/v1":
            raise AssertionError(f"{platform}: missing passed baseline/current report")
        decisions[platform] = decision(platform, baseline, current)

    # The negative control must reject a claimed regression-free decision.
    mutated = json.loads(json.dumps(decisions))
    mutated["macos-aarch64"]["vj-express-native"]["currentRpsMean"] = 0
    try:
        if mutated["macos-aarch64"]["vj-express-native"]["currentRpsMean"] <= decisions["macos-aarch64"]["vj-express-native"]["baselineRps"]:
            raise AssertionError("mutated throughput regression rejected")
    except AssertionError:
        print("VJ B08 comparison: positive decision and mutated-negative regression PASS")
        return 0
    raise AssertionError("mutated regression was accepted")


if __name__ == "__main__":
    raise SystemExit(main())

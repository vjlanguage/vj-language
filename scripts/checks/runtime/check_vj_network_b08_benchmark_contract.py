#!/usr/bin/env python3
"""Check that the B08 HTTP sweep records workload-end RSS correctly."""

from __future__ import annotations

import argparse
import copy
import json
from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "scripts/benchmarks/run_node_vj_http_benchmark.mjs"


def validate(source: str, report: dict) -> None:
    for snippet in ("const rssEndBytes = readRssBytes(child.pid);",
                    "rssDeltaBytes:",
                    "workload-end RSS minus readiness RSS"):
        if snippet not in source:
            raise ValueError(f"missing benchmark RSS contract: {snippet}")
    results = report.get("results")
    if not isinstance(results, list) or not results:
        raise ValueError("benchmark report has no results")
    for index, result in enumerate(results):
        start = result.get("rssBytes")
        end = result.get("rssEndBytes")
        delta = result.get("rssDeltaBytes")
        if not isinstance(start, (int, float)) or not isinstance(end, (int, float)):
            raise ValueError(f"result {index} is missing numeric RSS samples")
        if delta != end - start:
            raise ValueError(f"result {index} has inconsistent RSS delta")


def require_rejected(source: str, report: dict) -> None:
    mutated = copy.deepcopy(report)
    del mutated["results"][0]["rssEndBytes"]
    try:
        validate(source, mutated)
    except ValueError:
        return
    raise ValueError("missing workload-end RSS mutation was accepted")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("report", type=Path)
    args = parser.parse_args()
    source = SOURCE.read_text(encoding="utf-8")
    report = json.loads(args.report.read_text(encoding="utf-8"))
    validate(source, report)
    require_rejected(source, report)
    print("VJ B08 benchmark: workload-end RSS positive and missing-sample negative PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

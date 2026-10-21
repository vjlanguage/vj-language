#!/usr/bin/env python3
"""Assemble the current cross-runtime correctness gate without scoring performance."""
from __future__ import annotations

import argparse
import json
from pathlib import Path


def read(path: Path) -> dict:
    value = json.loads(path.read_text())
    if not isinstance(value, dict):
        raise ValueError(f"expected JSON object: {path}")
    return value


def require(condition: bool, message: str) -> None:
    if not condition:
        raise ValueError(message)


def blog(path: Path, lane: str) -> dict:
    result = read(path / "result.json")
    require(result.get("scope") == "VJ-vs-Node", f"Blog {lane} is not cross-runtime")
    require(result.get("nodeComparisons") == "acquired" and result.get("matchingPairs") == 75,
            f"Blog {lane} response population is incomplete")
    require(result.get("differences") == [], f"Blog {lane} has response/effect differences")
    return {"matchingPairs": 75, "differences": 0, "artifact": result.get("artifact")}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--prerequisite", type=Path, required=True)
    parser.add_argument("--http", type=Path, required=True)
    parser.add_argument("--blog-source", type=Path, required=True)
    parser.add_argument("--blog-program", type=Path, required=True)
    parser.add_argument("--blog-aot", type=Path, required=True)
    parser.add_argument("--worker", type=Path, required=True)
    parser.add_argument("--drain", type=Path, required=True)
    parser.add_argument("--computation", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()

    prerequisite = read(args.prerequisite)
    require(prerequisite.get("status") == "passed-vj-complete-prerequisite" and
            prerequisite.get("fullReplacementGate") is False and
            prerequisite.get("nodeComparisons") == "not run", "VJ prerequisite is not authenticated")

    http = read(args.http)
    require(http.get("casesPerRuntime") == 53 and http.get("mismatchCount") == 0,
            "HTTP equivalence is incomplete")

    blogs = {lane: blog(path, lane) for lane, path in {
        "source": args.blog_source, "program": args.blog_program, "aot": args.blog_aot}.items()}

    worker = read(args.worker)
    # The current worker checker records one semantically paired publication
    # per lane.  Accept that producer schema directly; the older bounded-case
    # fields belonged to the retired worker harness.
    lanes = worker.get("lanes", {})
    current_worker = (
        worker.get("status") == "passed-bounded-worker-equivalence" and
        worker.get("matchingCasePairs") == 18 and
        set(lanes) == {"source", "program", "aot"} and
        all(row.get("matchingCasePairs") == 6 and row.get("mismatches") == 0 and
            row.get("timingContract") for row in lanes.values())
    )
    legacy_worker = (
        worker.get("status") == "passed-scoped" and
        set(lanes) == {"source", "program", "aot"} and
        all(row.get("matchingEffects") is True and row.get("timingContract") is True
            and row.get("vj", {}).get("exitCode") == 0 and row.get("node", {}).get("exitCode") == 0
            for row in lanes.values())
    )
    require(current_worker or legacy_worker, "worker equivalence is incomplete")

    drain = read(args.drain)
    require(drain.get("status") in {"passed-bounded-http-drain", "passed-vj-only-http-drain"} and
            drain.get("matchingCasePairs") == 9 and drain.get("mismatches") == 0 and
            drain.get("inputStability") == "verified", "HTTP drain equivalence is incomplete")

    computation = read(args.computation)
    comparison = computation.get("comparison", {})
    require(computation.get("status") == "passed-exact-request-shape" and
            all(comparison.get(key) is True for key in (
                "metricVocabularyEqual", "terminalCountsEqual", "terminalIdentitiesEqual",
                "terminalOrderingEqual")), "computation cancellation equivalence is incomplete")

    report = {
        "schema": "vj-full-replacement-correctness-gate/v1",
        "status": "passed-full-replacement-correctness",
        "fullReplacementGate": True,
        "nodeComparisons": "correctness-only; performance not run",
        "performance": "unknown",
        "checks": {"http": {"casesPerRuntime": 53, "mismatches": 0}, "blog": blogs,
                    "worker": {"lanes": 3, "mismatches": 0},
                    "httpDrain": {"matchingCasePairs": 9, "mismatches": 0},
                    "computation": {"terminalOrderingEqual": True}},
        "remaining": [
            "independent startup, throughput, p95, CPU and memory measurements",
            "performance threshold evaluation",
        ],
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps({"status": report["status"], "fullReplacementGate": True,
                      "performance": report["performance"], "remaining": len(report["remaining"])}))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

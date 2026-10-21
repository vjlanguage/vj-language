#!/usr/bin/env python3
"""Seal current VJ Blog ordinary-workload tier evidence."""
from __future__ import annotations

import argparse
import hashlib
import json
import time
from pathlib import Path


def digest(path: Path) -> str:
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cohort", type=Path)
    args = parser.parse_args()
    repo = Path(__file__).resolve().parents[2]
    cohort = args.cohort.resolve()
    if cohort.parent != repo / "docs/plan/evidence":
        raise ValueError("cohort must be a repository-owned evidence directory")
    closeout = cohort / "closeout.json"
    if closeout.exists():
        raise ValueError("closeout already exists")
    report_path = cohort / "benchmark.json"
    report = json.loads(report_path.read_text())
    results = report.get("results", [])
    if len(results) != 1:
        raise ValueError("expected one ordinary Blog workload result")
    result = results[0]
    if result.get("statusCodes", {}).get("200") != 120:
        raise ValueError("validated response count is not 120")
    trace = result.get("baselineTierTrace")
    if not isinstance(trace, dict) or len(trace.get("tracePids", [])) != 1:
        raise ValueError("single-process tier trace is missing")
    phases = {str(event.get("phase", "")) for event in trace.get("events", [])}
    required = {
        "cpp.component-tier.promotion-enabled",
        "cpp.component-tier.native-baseline-published",
        "cpp.component-tier.jit-published",
        "cpp.component-tier.trace-published",
        "cpp.component-tier.native-promotion",
    }
    if not required <= phases:
        raise ValueError(f"required tier phases missing: {sorted(required - phases)}")
    if trace.get("deoptCount", 0) != 0:
        raise ValueError("ordinary workload recorded a deoptimization")
    producer = Path(report.get("vjBinary", ""))
    if not producer.is_file():
        raise ValueError("producer binary is missing from benchmark report")
    entries = []
    for path in sorted(cohort.rglob("*")):
        if path.is_symlink():
            raise ValueError("evidence symlinks are not accepted")
        if path.is_file() and path.name != "closeout.json":
            entries.append({"path": str(path.relative_to(cohort)), "bytes": path.stat().st_size,
                            "sha256": digest(path)})
    receipt = {
        "schema": "vjblog-tier-workload-closeout/v1",
        "closedAtUnixNs": time.time_ns(),
        "status": "acquisition sealed; cryptographic integrity verified",
        "verifiedSeal": True,
        "verifiedReplay": False,
        "performanceAcceptance": False,
        "scope": "current-producer-ordinary-vjblog-http-tier-workload",
        "producer": {"path": str(producer), "sha256": digest(producer)},
        "validatedResponses": 120,
        "routeCount": len({entry.get("path") for entry in result.get("responseContractEntries", [])}),
        "eventCounts": trace.get("eventCounts", {}),
        "deoptCount": trace.get("deoptCount", 0),
        "retainedEvidenceBytes": sum(entry["bytes"] for entry in entries),
        "entries": entries,
    }
    closeout.write_text(json.dumps(receipt, indent=2) + "\n")
    print(json.dumps({key: value for key, value in receipt.items() if key != "entries"}, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

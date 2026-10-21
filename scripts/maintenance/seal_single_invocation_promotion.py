#!/usr/bin/env python3
"""Seal a current VJ single-invocation promotion acquisition.

The seal authenticates the producer, the six scoped cases, and every retained
file.  It deliberately does not claim replay or performance acceptance.
"""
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
    acceptance_path = cohort / "acceptance.json"
    if not acceptance_path.is_file():
        raise ValueError("acceptance.json is missing")
    acceptance = json.loads(acceptance_path.read_text())
    if acceptance.get("status") not in {"passed-scoped", "passed-current-producer-scoped"}:
        raise ValueError("single-invocation acquisition did not pass")
    cases = acceptance.get("cases")
    if not isinstance(cases, dict) or set(cases) != {
        "helper-source", "helper-program", "helper-aot",
        "root-loop-source", "root-loop-program", "root-loop-aot",
    }:
        raise ValueError("unexpected single-invocation case population")
    if not all(case.get("passed") is True for case in cases.values()):
        raise ValueError("not all single-invocation cases passed")
    producer = acceptance.get("producer") or {}
    producer_path = Path(producer.get("path", ""))
    if not producer_path.is_file() or digest(producer_path) != producer.get("sha256"):
        raise ValueError("producer identity is missing or changed")
    if acceptance.get("performance") != "unknown" or acceptance.get("nodeComparisons") != "not run":
        raise ValueError("single-invocation acquisition cannot claim performance")
    entries = []
    for path in sorted(cohort.rglob("*")):
        if path.is_symlink():
            raise ValueError("evidence symlinks are not accepted")
        if path.is_file() and path.name != "closeout.json":
            entries.append({
                "path": str(path.relative_to(cohort)),
                "sha256": digest(path),
                "bytes": path.stat().st_size,
            })
    receipt = {
        "schema": "vj-single-invocation-promotion-closeout/v1",
        "closedAtUnixNs": time.time_ns(),
        "status": "acquisition sealed; cryptographic integrity verified",
        "verifiedSeal": True,
        "verifiedReplay": False,
        "replayStatus": "not claimed; VJ-only scoped acquisition",
        "performanceAcceptance": False,
        "producer": producer,
        "caseCount": len(cases),
        "retainedEvidenceBytes": sum(entry["bytes"] for entry in entries),
        "entries": entries,
    }
    closeout.write_text(json.dumps(receipt, indent=2) + "\n")
    print(json.dumps({key: value for key, value in receipt.items() if key != "entries"}, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

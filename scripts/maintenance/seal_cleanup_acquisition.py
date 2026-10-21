#!/usr/bin/env python3
"""Independently seal a VJ-only cleanup promotion and GC acquisition."""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import time


def digest(path: Path) -> str:
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cohort", type=Path)
    args = parser.parse_args()
    repo = Path(__file__).resolve().parents[2]
    cohort = args.cohort.resolve()
    if cohort.parent != repo / "docs/plan/evidence" or not cohort.name.startswith("telemetry-sustained-"):
        raise ValueError("not a repository-owned telemetry cohort")
    closeout = cohort / "closeout.json"
    if closeout.exists():
        raise ValueError("closeout already exists")
    report = json.loads((cohort / "acceptance.json").read_text())
    if report.get("status") != "passed-vj-only" or report.get("lanes") != 3:
        raise ValueError("cleanup acquisition did not complete all lanes")
    entries = []
    for lane in ("source", "program", "aot"):
        result_path = cohort / lane / "result.json"
        result = json.loads(result_path.read_text())
        if (result.get("status") != "passed-scoped" or result.get("promotionProbe") is not True
                or result.get("gcStress") is not True or result.get("iterations") != 512
                or result.get("cleanupBegin") is not True or result.get("cleanupComplete") is not True
                or result.get("ownedFileRemoved") is not True
                or result.get("tierFallback", {}).get("cleanupContinuedAfterJitFailure") is not True):
            raise ValueError(f"cleanup invariants incomplete: {lane}")
        trace = cohort / lane / "process" / "trace.jsonl"
        if digest(trace) != result.get("tierTraceSha256"):
            raise ValueError(f"trace identity drifted: {lane}")
    for path in sorted(cohort.rglob("*")):
        if path.is_symlink():
            raise ValueError("evidence symlinks are not accepted")
        if path.is_file():
            entries.append({"path": str(path.relative_to(cohort)), "sha256": digest(path),
                            "bytes": path.stat().st_size})
    receipt = {
        "schema": "vj-cleanup-tiered-closeout/v1",
        "closedAtUnixNs": time.time_ns(),
        "status": "acquisition sealed; cryptographic integrity verified",
        "verifiedReplay": False,
        "verifiedSeal": True,
        "replayStatus": "not claimed; VJ-only scoped acquisition",
        "lanes": ["source", "program", "aot"],
        "iterationsPerLane": 512,
        "gcStress": True,
        "retainedEvidenceBytes": sum(entry["bytes"] for entry in entries),
        "entries": entries,
        "sharedCachesDeleted": False,
        "scope": "cleanup ownership, promotion fallback, and GC root traces",
    }
    closeout.write_text(json.dumps(receipt, indent=2) + "\n")
    print(json.dumps({key: value for key, value in receipt.items() if key != "entries"}, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

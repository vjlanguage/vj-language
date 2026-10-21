#!/usr/bin/env python3
"""Seal a VJ-only Blog HTTP drain acquisition after integrity checks."""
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
    if report.get("status") != "passed-vj-only" or report.get("scope") != "VJ-only":
        raise ValueError("HTTP drain acquisition did not pass its VJ-only scope")
    if report.get("nodeComparisons") != "not run" or report.get("inputStability") != "verified":
        raise ValueError("HTTP drain evidence has an invalid comparison or input state")
    if report.get("cases") != 9:
        raise ValueError("HTTP drain case count is incomplete")
    entries = []
    for path in sorted(cohort.rglob("*")):
        if path.is_symlink():
            raise ValueError("evidence symlinks are not accepted")
        if path.is_file():
            entries.append({"path": str(path.relative_to(cohort)), "sha256": digest(path),
                            "bytes": path.stat().st_size})
    receipt = {
        "schema": "vj-http-drain-closeout/v1",
        "closedAtUnixNs": time.time_ns(),
        "status": "acquisition sealed; cryptographic integrity verified",
        "verifiedReplay": False,
        "verifiedSeal": True,
        "replayStatus": "not claimed; VJ-only scoped acquisition",
        "lanes": ["source", "program", "aot"],
        "cases": report["cases"],
        "retainedEvidenceBytes": sum(entry["bytes"] for entry in entries),
        "entries": entries,
        "sharedCachesDeleted": False,
        "scope": "VJ Blog HTTP drain, completion, effects, and shutdown",
    }
    closeout.write_text(json.dumps(receipt, indent=2) + "\n")
    print(json.dumps({key: value for key, value in receipt.items() if key != "entries"}, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

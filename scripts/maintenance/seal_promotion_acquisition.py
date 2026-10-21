#!/usr/bin/env python3
"""Seal a current VJ promotion acquisition after producer and case checks."""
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
    if (cohort / "closeout.json").exists():
        raise ValueError("closeout already exists")
    acceptance = json.loads((cohort / "acceptance.json").read_text())
    cases = acceptance.get("cases", {})
    if acceptance.get("status") != "passed-scoped" or len(cases) != 6 or any(not value.get("passed") for value in cases.values()):
        raise ValueError("promotion acquisition did not pass all six cases")
    producer = acceptance.get("producer", {})
    binary = Path(producer.get("path", ""))
    if not binary.is_absolute():
        binary = repo / binary
    if not binary.is_file() or digest(binary) != producer.get("sha256"):
        raise ValueError("promotion producer identity drifted")
    entries = []
    for path in sorted(cohort.rglob("*")):
        if path.is_symlink():
            raise ValueError("evidence symlinks are not accepted")
        if path.is_file():
            entries.append({"path": str(path.relative_to(cohort)), "sha256": digest(path),
                            "bytes": path.stat().st_size})
    receipt = {
        "schema": "vj-promotion-closeout/v1",
        "closedAtUnixNs": time.time_ns(),
        "status": "acquisition sealed; cryptographic integrity verified",
        "verifiedReplay": False,
        "verifiedSeal": True,
        "replayStatus": "not claimed; VJ-only scoped acquisition",
        "retainedEvidenceBytes": sum(entry["bytes"] for entry in entries),
        "entries": entries,
        "sharedCachesDeleted": False,
        "scope": "single-invocation-promotion/v1",
    }
    (cohort / "closeout.json").write_text(json.dumps(receipt, indent=2) + "\n")
    print(json.dumps({key: value for key, value in receipt.items() if key != "entries"}, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

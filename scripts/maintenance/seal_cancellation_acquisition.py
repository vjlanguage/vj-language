#!/usr/bin/env python3
"""Independently seal a completed computation-cancellation acquisition."""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import time


def digest(path: Path) -> str:
    stream = path.open("rb")
    try:
        return hashlib.file_digest(stream, "sha256").hexdigest()
    finally:
        stream.close()


def read_json(path: Path) -> dict:
    value = json.loads(path.read_text())
    if not isinstance(value, dict):
        raise ValueError(f"expected object: {path}")
    return value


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
    report = read_json(cohort / "acceptance.json")
    if report.get("status") != "passed-scoped" or report.get("fullReplacementGate") is not False:
        raise ValueError("acquisition is not a completed scoped qualification")
    observations = report.get("observations")
    if not isinstance(observations, list) or len(observations) != 9:
        raise ValueError("expected exactly nine lane/scenario observations")
    if any(row.get("status") != "passed-scoped" for row in observations):
        raise ValueError("all observations must pass before sealing")

    identities = read_json(cohort / "identities.json")
    if not identities or any(digest(Path(path)) != expected for path, expected in identities.items()):
        raise ValueError("acquisition input identity drifted")
    artifacts = read_json(cohort / "artifacts.json")
    if any(digest(Path(path)) != expected for path, expected in artifacts.items()):
        raise ValueError("generated artifact identity drifted")

    retained = []
    for row in observations:
        evidence = row.get("evidenceSha256")
        if not isinstance(evidence, dict) or not evidence:
            raise ValueError("observation has no authenticated evidence")
        directory = cohort / row["lane"] / row["scenario"] / "process"
        for name, expected in evidence.items():
            path = directory / name
            if not path.is_file() or digest(path) != expected:
                raise ValueError(f"observation evidence drifted: {path}")
            retained.append({"path": str(path.relative_to(cohort)), "sha256": expected,
                             "bytes": path.stat().st_size})

    entries = []
    for path in sorted(cohort.rglob("*")):
        if path.is_symlink():
            raise ValueError("evidence symlinks are not accepted")
        if path.is_file():
            entries.append({"path": str(path.relative_to(cohort)), "sha256": digest(path),
                            "bytes": path.stat().st_size})
    receipt = {
        "schema": "vj-computation-cancellation-closeout/v1",
        "closedAtUnixNs": time.time_ns(),
        "status": "acquisition sealed; cryptographic integrity verified",
        "verifiedReplay": False,
        "verifiedSeal": True,
        "replayStatus": "not claimed; this cohort is a scoped acquisition",
        "observations": len(observations),
        "validatedResponses": report.get("validatedResponses"),
        "retainedEvidenceBytes": sum(entry["bytes"] for entry in entries),
        "entries": entries,
        "sharedCachesDeleted": False,
        "scope": "HTTP computation cancellation and active shutdown only",
    }
    closeout.write_text(json.dumps(receipt, indent=2) + "\n")
    print(json.dumps({key: value for key, value in receipt.items() if key not in {"entries"}}, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

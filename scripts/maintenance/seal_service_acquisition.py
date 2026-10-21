#!/usr/bin/env python3
"""Independently seal a completed VJ service correctness acquisition."""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import time


def digest(path: Path) -> str:
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def read_json(path: Path) -> dict:
    value = json.loads(path.read_text())
    if not isinstance(value, dict):
        raise ValueError(f"expected JSON object: {path}")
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
    if set(report.get("lanes", {})) != {"source", "program", "aot"} or report.get("inputStability") != "verified":
        raise ValueError("service lane population or input stability is incomplete")
    expected_responses = {"expressValidatedResponses": 8, "blogValidatedResponses": 94}
    if any(row.get(key) != value for row in report["lanes"].values() for key, value in expected_responses.items()):
        raise ValueError("validated response population differs")
    identities = read_json(cohort / "identities.json")
    final_identities = read_json(cohort / "identities-final.json")
    if identities != final_identities or any(digest(Path(path)) != expected for path, expected in identities.items()):
        raise ValueError("service input identity drifted")
    artifacts = read_json(cohort / "artifact-identities.json")
    if any(digest(Path(path)) != expected for path, expected in artifacts.items()):
        raise ValueError("service artifact identity drifted")
    entries = []
    for path in sorted(cohort.rglob("*")):
        if path.is_symlink():
            raise ValueError("evidence symlinks are not accepted")
        if path.is_file():
            entries.append({"path": str(path.relative_to(cohort)), "sha256": digest(path),
                            "bytes": path.stat().st_size})
    receipt = {
        "schema": "vj-service-correctness-closeout/v1",
        "closedAtUnixNs": time.time_ns(),
        "status": "acquisition sealed; cryptographic integrity verified",
        "verifiedReplay": False,
        "verifiedSeal": True,
        "replayStatus": "not claimed; this cohort is a scoped VJ-only acquisition",
        "lanes": ["source", "program", "aot"],
        "validatedResponsesPerLane": expected_responses,
        "retainedEvidenceBytes": sum(entry["bytes"] for entry in entries),
        "entries": entries,
        "sharedCachesDeleted": False,
        "scope": "Express and VJ Blog service correctness only",
    }
    closeout.write_text(json.dumps(receipt, indent=2) + "\n")
    print(json.dumps({key: value for key, value in receipt.items() if key != "entries"}, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

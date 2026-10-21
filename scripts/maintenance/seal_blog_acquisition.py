#!/usr/bin/env python3
"""Independently seal a complete VJ-only Blog durable-effect acquisition."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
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
    result = json.loads((cohort / "result.json").read_text())
    state = json.loads((cohort / "state.json").read_text())
    if (result.get("scope") != "VJ-only" or result.get("casesPerRuntime") != 75
            or result.get("nodeComparisons") != "not run" or state.get("state") != "complete-vj-only-acquisition"):
        raise ValueError("Blog acquisition is not a completed VJ-only 75-case qualification")
    lane = result.get("lane", "source")
    if lane not in {"source", "program", "aot"} or state.get("lane") != lane:
        raise ValueError("Blog acquisition has an invalid execution lane")
    identities = json.loads((cohort / "identities.json").read_text())
    def identity_matches(path: str, expected: dict) -> bool:
        value = Path(path)
        if digest(value) != expected.get("sha256"):
            return False
        target = expected.get("symlinkTarget")
        return target is None or (value.is_symlink() and os.readlink(value) == target)

    if any(not identity_matches(path, expected) for path, expected in identities.items()):
        raise ValueError("Blog acquisition input identity drifted")
    artifact = result.get("artifact")
    if lane == "source":
        if artifact is not None:
            raise ValueError("source acquisition unexpectedly contains an artifact")
    else:
        if not isinstance(artifact, dict) or artifact.get("lane") not in (None, lane):
            raise ValueError("artifact identity is missing or belongs to another lane")
        artifact_path = Path(artifact["path"])
        if not artifact_path.is_file() or digest(artifact_path) != artifact.get("sha256"):
            raise ValueError("Blog acquisition artifact identity drifted")
    entries = []
    for path in sorted(cohort.rglob("*")):
        if path.is_symlink():
            raise ValueError("evidence symlinks are not accepted")
        if path.is_file():
            entries.append({"path": str(path.relative_to(cohort)), "sha256": digest(path),
                            "bytes": path.stat().st_size})
    receipt = {
        "schema": "vj-blog-complete-closeout/v1",
        "closedAtUnixNs": time.time_ns(),
        "status": "acquisition sealed; cryptographic integrity verified",
        "verifiedReplay": False,
        "verifiedSeal": True,
        "replayStatus": "not claimed; VJ-only scoped acquisition",
        "casesPerRuntime": 75,
        "lane": lane,
        "retainedEvidenceBytes": sum(entry["bytes"] for entry in entries),
        "entries": entries,
        "sharedCachesDeleted": False,
        "scope": "VJ Blog durable effects, responses, errors, and shutdown",
    }
    closeout.write_text(json.dumps(receipt, indent=2) + "\n")
    print(json.dumps({key: value for key, value in receipt.items() if key != "entries"}, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

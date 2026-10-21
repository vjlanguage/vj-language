#!/usr/bin/env python3
"""Seal a tier coverage result after authenticating its input archives."""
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
    result = json.loads((cohort / "result.json").read_text())
    acquisition = json.loads((cohort / "acquisition.json").read_text())
    if result.get("result") != "passed" or result.get("lanes") != ["aot", "program", "source"]:
        raise ValueError("tier coverage result did not pass required lanes")
    if result.get("fallbackLanes") != ["aot", "program", "source"]:
        raise ValueError("tier fallback result did not pass required lanes")
    if digest(cohort / "result.json") != acquisition.get("resultSha256"):
        raise ValueError("tier result changed after acquisition")
    for archive, expected in acquisition.get("inputArchives", {}).items():
        path = Path("/Users/linkworld01/.local/share/vj/evidence-archive") / archive
        if not path.is_file() or digest(path) != expected:
            raise ValueError(f"input archive changed: {archive}")
    entries = []
    for path in sorted(cohort.rglob("*")):
        if path.is_symlink():
            raise ValueError("evidence symlinks are not accepted")
        if path.is_file():
            entries.append({"path": str(path.relative_to(cohort)), "sha256": digest(path),
                            "bytes": path.stat().st_size})
    receipt = {
        "schema": "vj-tier-coverage-closeout/v1",
        "closedAtUnixNs": time.time_ns(),
        "status": "acquisition sealed; cryptographic integrity verified",
        "verifiedReplay": False,
        "verifiedSeal": True,
        "replayStatus": "not claimed; VJ-only scoped acquisition",
        "retainedEvidenceBytes": sum(entry["bytes"] for entry in entries),
        "entries": entries,
        "sharedCachesDeleted": False,
        "scope": "coordinated-tier-coverage/v1",
    }
    (cohort / "closeout.json").write_text(json.dumps(receipt, indent=2) + "\n")
    print(json.dumps({key: value for key, value in receipt.items() if key != "entries"}, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

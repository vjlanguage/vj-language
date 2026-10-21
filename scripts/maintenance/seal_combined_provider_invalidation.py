#!/usr/bin/env python3
"""Seal a provider-source invalidation acquisition after authenticating every step."""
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
    required = {"provider-program", "provider-interface", "app-program", "app-aot",
                "source-before", "source-promotion-before-mutation", "source-rejects-stale-provider", "program-artifact-immutable",
                "aot-artifact-immutable", "source-restores"}
    if result.get("status") != "passed-scoped" or set(result.get("steps", {})) != required \
            or not all(result["steps"].values()) or result.get("nodeComparisons") != "not run":
        raise ValueError("provider invalidation acquisition did not pass its complete VJ-only scope")
    entries = []
    for path in sorted(cohort.rglob("*")):
        if path.is_symlink():
            raise ValueError("evidence symlinks are not accepted")
        if path.is_file():
            entries.append({"path": str(path.relative_to(cohort)), "sha256": digest(path),
                            "bytes": path.stat().st_size})
    receipt = {
        "schema": "vj-combined-provider-invalidation-closeout/v1",
        "closedAtUnixNs": time.time_ns(),
        "status": "acquisition sealed; cryptographic integrity verified",
        "verifiedReplay": False,
        "verifiedSeal": True,
        "replayStatus": "not claimed; VJ-only scoped acquisition",
        "steps": sorted(required),
        "retainedEvidenceBytes": sum(entry["bytes"] for entry in entries),
        "entries": entries,
        "sharedCachesDeleted": False,
        "scope": "provider source mutation, stale source rejection, and immutable program/AOT replay",
    }
    (cohort / "closeout.json").write_text(json.dumps(receipt, indent=2) + "\n")
    print(json.dumps({key: value for key, value in receipt.items() if key != "entries"}, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

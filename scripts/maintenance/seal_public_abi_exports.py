#!/usr/bin/env python3
"""Seal a provenance-bound public ABI export inventory, including open gaps."""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import time


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cohort", type=Path)
    args = parser.parse_args()
    repo = Path(__file__).resolve().parents[2]
    cohort = args.cohort.resolve()
    if cohort.parent != repo / "docs/plan/evidence" or not cohort.name.startswith("telemetry-sustained-"):
        raise ValueError("not a repository-owned telemetry cohort")
    result = json.loads((cohort / "result.json").read_text(encoding="utf-8"))
    if result.get("status") != "audit-open" or not result.get("producer", {}).get("sha256"):
        raise ValueError("export inventory is not a producer-bound open audit")
    entries = []
    for path in sorted(cohort.rglob("*")):
        if path.is_symlink():
            raise ValueError("evidence symlinks are not accepted")
        if path.is_file():
            entries.append({"path": str(path.relative_to(cohort)), "sha256": digest(path),
                            "bytes": path.stat().st_size})
    receipt = {
        "schema": "vj-public-abi-export-inventory-closeout/v1",
        "closedAtUnixNs": time.time_ns(),
        "status": "audit sealed; open migration gap retained",
        "verifiedSeal": True,
        "verifiedReplay": False,
        "replayStatus": "not claimed; symbol inventory",
        "retainedEvidenceBytes": sum(entry["bytes"] for entry in entries),
        "entries": entries,
        "scope": result.get("scope"),
        "rootCause": result.get("rootCause"),
    }
    (cohort / "closeout.json").write_text(json.dumps(receipt, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({key: value for key, value in receipt.items() if key != "entries"}, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

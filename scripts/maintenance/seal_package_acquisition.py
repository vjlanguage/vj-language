#!/usr/bin/env python3
"""Independently seal a VJ-only package admission acquisition."""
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
    acceptance = json.loads((cohort / "acceptance.json").read_text())
    if acceptance.get("status") != "passed-vj-only":
        raise ValueError("package acquisition did not pass")
    files = acceptance.get("files", {})
    for name, expected in files.items():
        path = cohort / name
        if not path.is_file() or digest(path) != expected:
            raise ValueError(f"package evidence drifted: {path}")
    binary = acceptance.get("runtimeBinary") or acceptance.get("binary", {}).get("path")
    if binary:
        path = Path(binary)
        if not path.is_absolute():
            path = repo / path
        expected = acceptance.get("binary", {}).get("sha256")
        if expected and (not path.is_file() or digest(path) != expected):
            raise ValueError("package producer identity drifted")
    entries = []
    for path in sorted(cohort.rglob("*")):
        if path.is_symlink():
            raise ValueError("evidence symlinks are not accepted")
        if path.is_file():
            entries.append({"path": str(path.relative_to(cohort)), "sha256": digest(path),
                            "bytes": path.stat().st_size})
    receipt = {
        "schema": "vj-package-admission-closeout/v1",
        "closedAtUnixNs": time.time_ns(),
        "status": "acquisition sealed; cryptographic integrity verified",
        "verifiedReplay": False,
        "verifiedSeal": True,
        "replayStatus": "not claimed; VJ-only scoped acquisition",
        "retainedEvidenceBytes": sum(entry["bytes"] for entry in entries),
        "entries": entries,
        "sharedCachesDeleted": False,
        "scope": acceptance.get("schema", "package admission"),
    }
    closeout.write_text(json.dumps(receipt, indent=2) + "\n")
    print(json.dumps({key: value for key, value in receipt.items() if key != "entries"}, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

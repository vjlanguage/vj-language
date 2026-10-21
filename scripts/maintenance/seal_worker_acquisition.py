#!/usr/bin/env python3
"""Independently seal a VJ-only background-worker acquisition."""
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
    if report.get("status") not in {"passed-scoped", "passed-vj-only-worker-equivalence"} or set(report.get("lanes", {})) != {"source", "program", "aot"}:
        raise ValueError("worker acquisition did not complete all lanes")
    if report.get("status") == "passed-vj-only-worker-equivalence":
        if report.get("scope") != "VJ-only" or report.get("nodeComparisons") != "not run":
            raise ValueError("VJ-only worker acquisition has an invalid comparison scope")
        for lane, result in report["lanes"].items():
            if result.get("validatedCases") != 6 or result.get("nodeComparisons") != "not run":
                raise ValueError(f"worker case population incomplete: {lane}")
    else:
        required = ("productionWithoutAdmin", "schemaAndSeedPreserved", "dueAndFutureEffects",
                    "loopSignalShutdownAndClose", "activeNativeCancellationAndRollback",
                    "missingSchemaDiagnostic", "failureExitContract")
        for lane, result in report["lanes"].items():
            if any(not str(result.get(key, "")).startswith("passed") for key in required) or result.get("missingSchemaExit") != 1:
                raise ValueError(f"worker invariant incomplete: {lane}")
    identities = json.loads((cohort / "inputs.json").read_text())
    for path, expected in identities.items():
        value = Path(path)
        expected_sha = expected if isinstance(expected, str) else expected.get("sha256")
        target = None if isinstance(expected, str) else expected.get("symlinkTarget")
        if not value.is_file() or digest(value) != expected_sha or (target is not None and (not value.is_symlink() or value.readlink().as_posix() != target)):
            raise ValueError(f"worker input identity drifted: {path}")
    entries = []
    for path in sorted(cohort.rglob("*")):
        if path.is_symlink():
            raise ValueError("evidence symlinks are not accepted")
        if path.is_file():
            entries.append({"path": str(path.relative_to(cohort)), "sha256": digest(path),
                            "bytes": path.stat().st_size})
    receipt = {
        "schema": "vj-worker-owner-closeout/v1",
        "closedAtUnixNs": time.time_ns(),
        "status": "acquisition sealed; cryptographic integrity verified",
        "verifiedReplay": False,
        "verifiedSeal": True,
        "replayStatus": "not claimed; VJ-only scoped acquisition",
        "lanes": ["source", "program", "aot"],
        "retainedEvidenceBytes": sum(entry["bytes"] for entry in entries),
        "entries": entries,
        "sharedCachesDeleted": False,
        "scope": "background publication worker ownership and cancellation",
    }
    closeout.write_text(json.dumps(receipt, indent=2) + "\n")
    print(json.dumps({key: value for key, value in receipt.items() if key != "entries"}, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

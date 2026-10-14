#!/usr/bin/env python3
"""Seal a terminal telemetry acquisition without deleting leased parent products."""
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
    parser.add_argument("stage", type=Path)
    args = parser.parse_args()
    repo = Path(__file__).resolve().parents[2]
    stage = args.stage.resolve()
    if stage.parent != repo / "docs/plan/evidence" or not stage.name.startswith("telemetry-sustained-"):
        raise ValueError("Not an experiment-owned telemetry evidence directory")
    report = json.loads((stage / "acquisition.json").read_text())
    replay = json.loads((stage / "independent-replay-v2.json").read_text())
    if replay["schema"] != "vj-telemetry-independent-replay/v2":
        raise ValueError("Replay input authentication required")
    expected = {(number, lane) for number in range(1, report["rounds"] + 1)
                for lane in ["source", "artifact", "node"]}
    for rows in [report["rows"], replay["rows"]]:
        if len(rows) != len(expected) or {(row["round"], row["lane"]) for row in rows} != expected:
            raise ValueError("Incomplete, duplicate or unexpected acquisition population")
    required = {"acquisition.json"} | {
        f"round-{number:02d}-{lane}/{name}" for number, lane in expected
        for name in ["lane.json.gz", "client-summary.json"]}
    if report.get("sampleSourceSeconds", 0):
        required |= {f"round-{number:02d}-source/sample.txt.gz"
                     for number in range(1, report["rounds"] + 1)}
    if set(replay["consumedInputs"]) != required:
        raise ValueError("Replay input population differs")
    for name, identity in replay["consumedInputs"].items():
        if digest(stage / name) != identity:
            raise ValueError("Evidence changed after replay")
    if report["failure"] or replay["failure"] or report.get("inputsUnchanged") is not True:
        raise ValueError("Failed/incomplete acquisitions require explicit failure closeout")
    for row in replay["rows"]:
        path = stage / f"round-{row['round']:02d}-{row['lane']}" / "responses.jsonl.gz"
        if digest(path) != row["archiveSha256"]:
            raise ValueError("Replay-authenticated response archive changed")
    for row in report["rows"]:
        retirement_names = ["serverRetirement", "clientRetirement"]
        if row.get("sampleSeconds", 0):
            if report.get("performanceScoresExcluded") is not True or row.get("performanceScoresExcluded") is not True:
                raise ValueError("Sampled acquisition must exclude performance scores")
            retirement_names.append("samplerRetirement")
        for key in retirement_names:
            receipt = row[key]
            if receipt["exitCode"] != 0 or receipt["forced"] or not receipt["groupRetired"] or not receipt["logReadersRetired"]:
                raise ValueError("Owned process/log retirement unproved")
    if list(stage.rglob("*.partial")) or list(stage.rglob("*.pending")):
        raise ValueError("Unfinished writes require investigation before sealing")
    entries = []
    for path in sorted(stage.rglob("*")):
        if path.is_symlink():
            raise ValueError("Evidence symlinks are not accepted")
        if path.is_file():
            entries.append({"path": str(path.relative_to(stage)), "sha256": digest(path), "bytes": path.stat().st_size})
    receipt = {"schema": "vj-telemetry-closeout/v1", "closedAtUnixNs": time.time_ns(),
               "status": "acquisition sealed; compressed response evidence retained",
               "performanceAcceptance": False, "verifiedReplay": True, "ownedProcessesRetired": True,
               "retainedEvidenceBytes": sum(entry["bytes"] for entry in entries), "entries": entries,
               "ownedGeneratedProducts": [], "releasedGeneratedProductBytes": 0,
               "borrowedGeneration": report["productStage"],
               "borrowedProductLease": "released by this acquisition; retained by parent goal for further controls",
               "sharedCachesDeleted": False,
               "limits": "Capacity qualification and the overall language goal are independent of this seal"}
    with (stage / "closeout.json").open("x") as stream:
        json.dump(receipt, stream, indent=2)
        stream.write("\n")
    print(json.dumps({k: value for k, value in receipt.items() if k != "entries"}, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

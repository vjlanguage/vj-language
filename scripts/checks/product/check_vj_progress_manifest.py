#!/usr/bin/env python3
"""Validate the fixed VJ progress manifest and print live/final progress."""
from __future__ import annotations
import hashlib
import json
import sys
from pathlib import Path

VALID = {"todo", "running", "pass", "fail", "blocked", "unknown", "partial"}

def main() -> int:
    path = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("docs/plan/metrics/vj-progress-manifest.json")
    data = json.loads(path.read_text())
    tasks = data.get("tasks", [])
    lock_path = path.with_name("vj-progress-manifest.lock.json")
    if not lock_path.is_file():
        raise SystemExit(f"missing manifest lock: {lock_path}")
    lock = json.loads(lock_path.read_text())
    if len(tasks) != 40:
        raise SystemExit(f"expected fixed 40 tasks, got {len(tasks)}")
    ids = [t.get("id") for t in tasks]
    lock_identity = [{"id": t.get("id"), "unit": t.get("unit"), "weight": t.get("weight")} for t in tasks]
    lock_payload = {"schema": lock["schema"], "manifestSchema": lock["manifestSchema"], "version": lock["version"], "taskCount": lock["taskCount"], "fixedWeightTotal": lock["fixedWeightTotal"], "taskIdentity": lock_identity}
    canonical = json.dumps(lock_payload, ensure_ascii=False, separators=(",", ":"), sort_keys=True).encode()
    if hashlib.sha256(canonical).hexdigest() != lock.get("canonicalSha256"):
        raise SystemExit("manifest denominator/identity does not match lock")
    if len(set(ids)) != len(ids):
        raise SystemExit("duplicate task id")
    total = sum(float(t.get("weight", 0)) for t in tasks)
    if abs(total - 100.0) > 1e-9:
        raise SystemExit(f"weights must total 100, got {total}")
    if any(t.get("status") not in VALID for t in tasks):
        raise SystemExit("invalid task status")
    units = data.get("finalUnits", [])
    if len(units) != 8:
        raise SystemExit(f"expected 8 final units, got {len(units)}")
    unit_ids = {u.get("id") for u in units}
    if unit_ids != set(range(1, 9)):
        raise SystemExit("final unit ids must be 1..8")
    if any(t.get("unit") not in unit_ids for t in tasks):
        raise SystemExit("task references unknown final unit")
    live = sum(float(t["weight"]) for t in tasks if t["status"] == "pass")
    complete = sum(1 for u in units if all(t["status"] == "pass" for t in tasks if t["unit"] == u["id"]))
    if complete == 8:
        final = 100.0
    else:
        final = complete / 8 * 100
    print(json.dumps({"status": "pass", "taskCount": len(tasks), "liveTaskProgressPercent": round(live, 2), "finalDeliveryProgressPercent": round(final, 2), "finalUnitsClosed": complete, "finalUnitsTotal": 8}, ensure_ascii=False))
    return 0

if __name__ == "__main__":
    raise SystemExit(main())

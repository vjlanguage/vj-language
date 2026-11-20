#!/usr/bin/env python3
"""Reconcile the retained ARM64 P2 Blog candidate-memory bounds across lanes."""

from __future__ import annotations

import hashlib
import json
from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
EVIDENCE = ROOT / "docs/plan/evidence/ga-modules"
MANIFEST = EVIDENCE / "p2-current-producer-promotion-event-reconciliation-20261113-local/evidence-manifest.json"
PROMOTION_RESULT = EVIDENCE / "p2-current-producer-promotion-event-reconciliation-20261113-local/result.json"
LANES = ("source", "program", "aot")
EXPECTED_TARGET = "aarch64-macos.27.2.1...27.2.1-none"
EXPECTED_PRODUCER = "fd52a3e625805392b5ee955aaeede7cdf20eb2260b0c04bf8906cf8f2aff7b74"
EXPECTED_QUOTA = 67_108_864


def read_json(path: Path) -> dict[str, object]:
    value = json.loads(path.read_text(encoding="utf-8"))
    if not isinstance(value, dict):
        raise ValueError(f"expected JSON object: {path.relative_to(ROOT)}")
    return value


def main() -> int:
    manifest = read_json(MANIFEST)
    if manifest.get("schema") != "vj.ga-module-evidence-manifest.v1":
        raise ValueError("unexpected evidence manifest schema")
    promotion = read_json(PROMOTION_RESULT)
    if (promotion.get("status") != "passed" or
            promotion.get("targetTriple") != EXPECTED_TARGET or
            promotion.get("producerSha256") != EXPECTED_PRODUCER or
            promotion.get("workload") != "Blog API, 133 retained request-tier events per lane"):
        raise ValueError("promotion reconciliation is outside the accepted target/workload")
    promotion_lanes = promotion.get("lanes")
    if not isinstance(promotion_lanes, list):
        raise ValueError("promotion reconciliation has no lane identities")
    promotion_by_lane = {
        row.get("lane"): row for row in promotion_lanes if isinstance(row, dict)
    }
    if set(promotion_by_lane) != set(LANES):
        raise ValueError("promotion reconciliation does not cover exactly the three lanes")

    indexed: dict[str, dict[str, object]] = {}
    for entry in manifest.get("files", []):
        if not isinstance(entry, dict):
            continue
        lane = entry.get("lane")
        path = entry.get("path")
        if lane in LANES and isinstance(path, str) and path.endswith("/cost.json"):
            indexed[lane] = entry
    if set(indexed) != set(LANES):
        raise ValueError("manifest does not retain exactly the three lane cost profiles")
    producer_rows = [
        row for row in manifest.get("files", [])
        if isinstance(row, dict) and str(row.get("path", "")).endswith("/bin/vj")
    ]
    if len(producer_rows) != 1 or producer_rows[0].get("sha256") != EXPECTED_PRODUCER:
        raise ValueError("evidence manifest does not identify the exact ARM64 producer")

    output: dict[str, object] = {
        "schema": "vj.p2-blog-candidate-memory-bound-reconciliation.v1",
        "targetTriple": EXPECTED_TARGET,
        "producerSha256": EXPECTED_PRODUCER,
        "workload": "ARM64 ReleaseFast Blog API; 133 retained request-tier events per lane",
        "quotaBytes": EXPECTED_QUOTA,
        "lanes": {},
    }
    lane_results: dict[str, object] = {}
    for lane in LANES:
        entry = indexed[lane]
        path = ROOT / str(entry["path"])
        content = path.read_bytes()
        if len(content) != entry.get("bytes") or hashlib.sha256(content).hexdigest() != entry.get("sha256"):
            raise ValueError(f"retained {lane} cost evidence does not match its manifest")
        cost = json.loads(content)
        lane_identity = promotion_by_lane[lane]
        if (cost.get("processId") != lane_identity.get("processId") or
                entry.get("sha256") != lane_identity.get("costSha256") or
                lane_identity.get("requestEventCount") != 133):
            raise ValueError(f"{lane} cost profile differs from its 133-event request attribution")
        generation = cost.get("candidateGeneration")
        if not isinstance(generation, dict):
            raise ValueError(f"{lane} candidate-generation profile is missing")
        memory = generation.get("memory")
        if not isinstance(memory, dict):
            raise ValueError(f"{lane} candidate-memory profile is missing")
        quota = memory.get("quotaBytes")
        peak = memory.get("peakReservedBytes")
        owner_peak = memory.get("ownerPeakReservedBytes")
        after_attempt = memory.get("maxOwnerReservedBytesAfterAttempt")
        attempts = memory.get("completedAttempts")
        submitted = generation.get("submitted")
        if any(not isinstance(value, int) for value in (peak, owner_peak, after_attempt, attempts, submitted)):
            raise ValueError(f"{lane} memory counters are incomplete")
        if lane == "aot":
            if any((quota, attempts, submitted, peak, owner_peak, after_attempt)):
                raise ValueError("AOT lane unexpectedly recorded source/program candidate allocation")
        else:
            if quota != EXPECTED_QUOTA:
                raise ValueError(f"{lane} memory quota differs from the P2 owner bound")
            if peak > quota or owner_peak > quota or after_attempt > quota or owner_peak > peak:
                raise ValueError(f"{lane} candidate reservation exceeds or contradicts the owner bound")
            if attempts <= 0 or submitted <= 0:
                raise ValueError(f"{lane} did not exercise candidate allocation")
        lane_results[lane] = {
            "processId": cost.get("processId"),
            "completedAttempts": attempts,
            "submitted": submitted,
            "peakReservedBytes": peak,
            "ownerPeakReservedBytes": owner_peak,
            "maxOwnerReservedBytesAfterAttempt": after_attempt,
            "remainingOwnerHeadroomBytes": quota - owner_peak if lane != "aot" else None,
            "quotaBytes": quota,
            "costEvidence": str(path.relative_to(ROOT)),
            "costSha256": entry.get("sha256"),
        }
    output["lanes"] = lane_results
    output["status"] = "passed"
    print(json.dumps(output, ensure_ascii=False, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

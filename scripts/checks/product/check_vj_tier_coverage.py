#!/usr/bin/env python3
"""Audit coordinated execution-tier coverage from an authenticated service run."""

from __future__ import annotations

import argparse
import io
import json
from pathlib import Path
import tarfile
from typing import Any


JSON = dict[str, Any]
REQUIRED_LANES = {"source", "program", "aot"}
REQUIRED_TIERS = ("typedSlot", "baseline", "jit", "trace", "optimized")


def require(condition: bool, message: str) -> None:
    if not condition:
        raise SystemExit(f"tier coverage check: FAIL: {message}")


def observation_records(root: Path) -> list[tuple[str, JSON]]:
    """Read tier observations from an expanded cohort or its verified archive."""
    if root.is_file():
        records = []
        with tarfile.open(root, "r:gz") as archive:
            for member in archive:
                if not member.isfile() or not member.name.endswith("/tier-observations.json"):
                    continue
                payload = archive.extractfile(member)
                require(payload is not None, f"cannot read {member.name}")
                records.append((member.name, json.load(io.TextIOWrapper(payload, encoding="utf-8"))))
        return sorted(records)
    return [(str(path), json.loads(path.read_text(encoding="utf-8")))
            for path in sorted(
                path for lane in sorted(REQUIRED_LANES)
                for path in (root / lane).glob("**/tier-observations.json"))]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("evidence", type=Path, help="service evidence directory")
    parser.add_argument("--fallback-evidence", type=Path,
                        help="cleanup-tiered evidence directory with promotion/fallback results")
    args = parser.parse_args()
    root = args.evidence.resolve()
    # Traverse lanes explicitly so the evidence scope is deterministic.
    observations = observation_records(root)
    require(observations, "no tier observations found")
    observed_lanes: set[str] = set()
    tier_totals = {tier: {"attempts": 0, "instructions": 0} for tier in REQUIRED_TIERS}
    borrowed_profiles = 0
    identities: set[tuple[str, int]] = set()
    for path, record in observations:
        lane = record.get("lane")
        require(lane in REQUIRED_LANES, f"unexpected lane in {path}")
        observed_lanes.add(lane)
        process_id = record.get("processId")
        entry_function = record.get("entryFunction")
        require(type(process_id) is int and process_id > 0, f"invalid process identity in {path}")
        require(type(entry_function) is int, f"invalid entry identity in {path}")
        identities.add((lane, process_id))
        tiers = record.get("tiers")
        require(isinstance(tiers, dict), f"missing tier map in {path}")
        for tier in REQUIRED_TIERS:
            value = tiers.get(tier)
            require(isinstance(value, dict), f"missing {tier} tier in {path}")
            attempts = value.get("attempts", 0)
            instructions = value.get("instructions", 0)
            require(type(attempts) is int and attempts >= 0, f"invalid {tier} attempts in {path}")
            require(type(instructions) is int and instructions >= 0, f"invalid {tier} instructions in {path}")
            tier_totals[tier]["attempts"] += attempts
            tier_totals[tier]["instructions"] += instructions
        borrowed = tiers.get("borrowed")
        require(isinstance(borrowed, dict) and borrowed.get("overlapsRootedBudget") is True,
                f"borrowed overlap declaration missing in {path}")
        borrowed_profiles += 1
    require(observed_lanes == REQUIRED_LANES, f"lane coverage is {sorted(observed_lanes)}")
    require(all(values["attempts"] > 0 or values["instructions"] > 0 for values in tier_totals.values()),
            "not every coordinated tier executed at least one instruction")
    fallback_lanes: list[str] = []
    if args.fallback_evidence:
        fallback_root = args.fallback_evidence.resolve()
        if fallback_root.is_file():
            fallback_records = []
            with tarfile.open(fallback_root, "r:gz") as archive:
                for member in archive:
                    if member.isfile() and member.name.endswith("/result.json"):
                        payload = archive.extractfile(member)
                        require(payload is not None, f"cannot read {member.name}")
                        fallback_records.append((member.name, json.load(io.TextIOWrapper(payload, encoding="utf-8"))))
        else:
            fallback_records = [(str(path), json.loads(path.read_text(encoding="utf-8")))
                                for path in sorted(fallback_root.glob("*/result.json"))]
        for path, record in fallback_records:
            require(record.get("promotionProbe") is True, f"promotion probe missing in {path}")
            fallback = record.get("tierFallback")
            require(isinstance(fallback, dict) and type(fallback.get("jitFailed")) is int
                    and fallback["jitFailed"] > 0
                    and fallback.get("cleanupContinuedAfterJitFailure") is True,
                    f"JIT failure did not prove fallback continuity in {path}")
            fallback_lanes.append(record.get("lane", Path(path).parent.name))
        require(set(fallback_lanes) == REQUIRED_LANES,
                f"fallback lane coverage is {sorted(set(fallback_lanes))}")
    result = {
        "schema": "vj.coordinated-tier-coverage.v1",
        "scope": "current service evidence",
        "evidence": str(root),
        "lanes": sorted(observed_lanes),
        "observationFiles": len(observations),
        "borrowedOverlapProfiles": borrowed_profiles,
        "fallbackLanes": sorted(fallback_lanes),
        "tierTotals": tier_totals,
        "identities": [{"lane": lane, "processId": process_id} for lane, process_id in sorted(identities)],
        "result": "passed",
        "nodeComparisons": "not run",
        "performance": "unknown",
    }
    print(json.dumps(result, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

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


def require_source_program_optimized(
    lane_tier_totals: dict[str, dict[str, dict[str, int]]],
    lane_borrowed_totals: dict[str, dict[str, dict[str, int]]] | None = None,
) -> None:
    """Prevent AOT coverage from masking missing optimized source/program work.

    Borrowed direct-call execution is deliberately reported separately from
    rooted catalog execution because the two paths have different GC/root
    ownership.  It still is real optimized execution and must count for lane
    coverage; folding it into rooted counters would corrupt that ownership
    boundary.
    """
    borrowed_totals = lane_borrowed_totals or {}
    for lane in ("source", "program"):
        rooted = lane_tier_totals.get(lane, {}).get("optimized", {}).get("instructions", 0)
        borrowed = borrowed_totals.get(lane, {}).get("optimized", {}).get("instructions", 0)
        require(type(rooted) is int and rooted >= 0 and
                type(borrowed) is int and borrowed >= 0 and rooted + borrowed > 0,
                f"{lane} lane has no optimized instructions")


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
    tier_totals = {
        tier: {
            "attempts": 0,
            "instructions": 0,
            "completedInstructions": 0 if tier == "trace" else None,
            **({"exits": 0} if tier == "trace" else {}),
        }
        for tier in REQUIRED_TIERS
    }
    tier_totals_by_lane = {
        lane: {
            tier: {
                "attempts": 0,
                "instructions": 0,
                "completedInstructions": 0 if tier == "trace" else None,
                **({"exits": 0} if tier == "trace" else {}),
            }
            for tier in REQUIRED_TIERS
        }
        for lane in sorted(REQUIRED_LANES)
    }
    borrowed_tier_totals_by_lane = {
        lane: {
            tier: {"attempts": 0, "instructions": 0, "completedInstructions": None}
            for tier in ("baseline", "jit", "optimized")
        }
        for lane in sorted(REQUIRED_LANES)
    }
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
            # Older observations copied dispatch/budget counts into this
            # field. Validate them, but only trace has a completion counter.
            completed = value.get("completedInstructions")
            require(type(attempts) is int and attempts >= 0, f"invalid {tier} attempts in {path}")
            require(type(instructions) is int and instructions >= 0, f"invalid {tier} instructions in {path}")
            require(completed is None or (type(completed) is int and completed >= 0),
                    f"invalid {tier} completed instructions in {path}")
            require(completed is None or completed <= instructions,
                    f"{tier} completed instructions exceed instructions in {path}")
            require(instructions == 0 or attempts > 0,
                    f"{tier} instructions require a tier attempt in {path}")
            require(completed is None or completed == 0 or attempts > 0,
                    f"{tier} completed instructions require a tier attempt in {path}")
            if tier == "trace":
                exits = value.get("exits", 0)
                require(type(exits) is int and exits >= 0,
                        f"invalid trace exits in {path}")
                require(exits == 0 or attempts > 0,
                        f"trace exits require a trace attempt in {path}")
                require(exits <= attempts,
                        f"trace exits exceed trace attempts in {path}")
            tier_totals[tier]["attempts"] += attempts
            tier_totals[tier]["instructions"] += instructions
            tier_totals_by_lane[lane][tier]["attempts"] += attempts
            tier_totals_by_lane[lane][tier]["instructions"] += instructions
            if tier == "trace":
                for aggregate in (tier_totals[tier], tier_totals_by_lane[lane][tier]):
                    previous = aggregate["completedInstructions"]
                    aggregate["completedInstructions"] = (
                        previous + completed if previous is not None and completed is not None else None)
                tier_totals[tier]["exits"] += exits
                tier_totals_by_lane[lane][tier]["exits"] += exits
        accounting = tiers.get("accounting")
        require(isinstance(accounting, dict), f"missing tier accounting in {path}")
        orphan_exits = record.get("execution", {}).get("nativeTraceOrphanExits", 0) \
            if isinstance(record.get("execution"), dict) else 0
        orphan_completions = record.get("execution", {}).get("nativeTraceOrphanCompletions", 0) \
            if isinstance(record.get("execution"), dict) else 0
        require(type(orphan_exits) is int and orphan_exits == 0,
                f"trace orphan exits present in {path}")
        require(type(orphan_completions) is int and orphan_completions == 0,
                f"trace orphan completions present in {path}")
        accounting_counts = {}
        for field in ("directCalls", "directCompletions", "directFallbacks",
                      "indirectFallbacks", "fallbacks", "nativeHandoffs"):
            value = accounting.get(field)
            require(type(value) is int and value >= 0,
                    f"invalid accounting field {field} in {path}")
            accounting_counts[field] = value
        require(accounting_counts["directCompletions"] + accounting_counts["directFallbacks"] <=
                accounting_counts["directCalls"],
                f"direct terminal outcomes exceed calls in {path}")
        require(accounting_counts["fallbacks"] ==
                accounting_counts["directFallbacks"] + accounting_counts["indirectFallbacks"],
                f"fallback aggregate disagrees with direct/indirect counts in {path}")
        deoptimization = accounting.get("deoptimization")
        require(deoptimization == "unknown" or
                (type(deoptimization) is int and deoptimization >= 0),
                f"invalid deoptimization accounting in {path}")
        borrowed = tiers.get("borrowed")
        require(isinstance(borrowed, dict) and borrowed.get("overlapsRootedBudget") is True,
                f"borrowed overlap declaration missing in {path}")
        borrowed_catalogs = borrowed.get("catalogs")
        require(isinstance(borrowed_catalogs, dict), f"borrowed catalog totals missing in {path}")
        for tier in ("baseline", "jit", "optimized"):
            value = borrowed_catalogs.get(tier)
            require(isinstance(value, dict), f"missing borrowed {tier} tier in {path}")
            for field in ("attempts", "instructions"):
                count = value.get(field)
                require(type(count) is int and count >= 0,
                        f"invalid borrowed {tier} {field} in {path}")
            completed = value.get("completedInstructions")
            require(completed is None or (type(completed) is int and 0 <= completed <= value["instructions"]),
                    f"borrowed {tier} completions exceed instructions in {path}")
            require(value["instructions"] == 0 or value["attempts"] > 0,
                    f"borrowed {tier} instructions require an acquired entry in {path}")
            borrowed_tier_totals_by_lane[lane][tier]["attempts"] += value["attempts"]
            borrowed_tier_totals_by_lane[lane][tier]["instructions"] += value["instructions"]
        borrowed_profiles += 1
    require(observed_lanes == REQUIRED_LANES, f"lane coverage is {sorted(observed_lanes)}")
    require_source_program_optimized(tier_totals_by_lane, borrowed_tier_totals_by_lane)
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
        "tierTotalsByLane": tier_totals_by_lane,
        "borrowedTierTotalsByLane": borrowed_tier_totals_by_lane,
        "identities": [{"lane": lane, "processId": process_id} for lane, process_id in sorted(identities)],
        "result": "passed",
        "nodeComparisons": "not run",
        "performance": "unknown",
    }
    print(json.dumps(result, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

#!/usr/bin/env python3
"""Reconcile rooted native-tier counters in retained current-producer evidence."""

from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import sys
from typing import Any


LANES = ("source", "program", "aot")
NATIVE_TIERS = ("baseline", "jit", "optimized")
EVENT_TIER_INDEX = {"baseline": 0, "jit": 1, "optimized": 2, "trace": 3}


def read_json(path: Path) -> dict[str, Any]:
    value = json.loads(path.read_text(encoding="utf-8"))
    if not isinstance(value, dict):
        raise ValueError(f"{path}: expected a JSON object")
    return value


def sum_vector(rows: list[dict[str, Any]], field: str, index: int, width: int) -> int:
    return sum(int((row.get(field) or [0] * width)[index]) for row in rows)


def reconcile_lane(lane: str, root: Path) -> dict[str, Any]:
    tier_path = root / "tier-observations.json"
    cost_path = root / "cost.json"
    report = read_json(tier_path)
    cost = read_json(cost_path)
    errors: list[str] = []
    if report.get("lane") != lane:
        errors.append(f"lane label is {report.get('lane')!r}, expected {lane!r}")
    if report.get("processId") != cost.get("processId"):
        errors.append("tier observations and cost report have different process IDs")
    expected_cost_sha = report.get("evidenceSha256", {}).get("cost.json")
    if expected_cost_sha != hashlib.sha256(cost_path.read_bytes()).hexdigest():
        errors.append("tier-observations cost.json digest does not match the retained cost report")

    event = cost.get("requestTierEventAttribution", {})
    if event.get("incomplete") is not False:
        errors.append("request tier-event attribution is incomplete")
    if event.get("evictedAggregateIncomplete") is not False:
        errors.append("evicted request tier-event aggregate is incomplete")
    rows = event.get("entries", [])
    unattributed = event.get("unattributed", {})
    evicted = event.get("evicted", {})
    accounting = report.get("tiers", {}).get("accounting", {})
    per_tier_attempts = accounting.get("nativeOpcodeAttemptsByTier", {})
    per_tier_completions = accounting.get("nativeOpcodeCompletionsByTier", {})
    function_rows = report.get("functions", [])
    function_attempts = [0, 0, 0]
    function_instructions = [0, 0, 0]
    for function in function_rows:
        for index, value in enumerate(function.get("rootedTierAttempts", [])):
            function_attempts[index] += int(value)
        for index, value in enumerate(function.get("rootedTierInstructions", [])):
            function_instructions[index] += int(value)

    tier_results: dict[str, Any] = {}
    for name in NATIVE_TIERS:
        index = EVENT_TIER_INDEX[name]
        tier = report.get("tiers", {}).get(name, {})
        attempts = int(tier.get("attempts", 0))
        instructions = int(tier.get("instructions", 0))
        opcode_attempts = int(tier.get("opcodeAttempts", 0))
        completions = int(tier.get("completedInstructions", 0))
        if tier.get("attemptUnit") != "rooted-native-entry":
            errors.append(f"{name}: unexpected attempt unit {tier.get('attemptUnit')!r}")
        if tier.get("instructionUnit") != "rooted-consumed-budget-steps":
            errors.append(f"{name}: unexpected instruction unit {tier.get('instructionUnit')!r}")
        if tier.get("completionUnit") != "successful-native-opcode-commits":
            errors.append(f"{name}: unexpected completion unit {tier.get('completionUnit')!r}")
        if per_tier_attempts.get(name) != opcode_attempts:
            errors.append(f"{name}: process opcode attempts disagree with per-tier accounting")
        if per_tier_completions.get(name) != completions:
            errors.append(f"{name}: process opcode completions disagree with per-tier accounting")
        if function_attempts[index] != attempts:
            errors.append(f"{name}: function rooted attempts disagree with process totals")
        if function_instructions[index] != instructions:
            errors.append(f"{name}: function rooted instructions disagree with process totals")

        reconciled = {
            "attempts": sum_vector(rows, "tierEntries", index, 3)
                + int((unattributed.get("tierEntries") or [0, 0, 0])[index])
                + int((evicted.get("tierEntries") or [0, 0, 0])[index]),
            "instructions": sum_vector(rows, "tierInstructions", index, 3)
                + int((unattributed.get("tierInstructions") or [0, 0, 0])[index])
                + int((evicted.get("tierInstructions") or [0, 0, 0])[index]),
            "opcodeAttempts": sum_vector(rows, "opcodeAttempts", index, 4)
                + int((unattributed.get("opcodeAttempts") or [0] * 4)[index])
                + int((evicted.get("opcodeAttempts") or [0] * 4)[index]),
            "completions": sum_vector(rows, "opcodeCompletions", index, 4)
                + int((unattributed.get("opcodeCompletions") or [0] * 4)[index])
                + int((evicted.get("opcodeCompletions") or [0] * 4)[index]),
        }
        expected = {
            "attempts": attempts,
            "instructions": instructions,
            "opcodeAttempts": opcode_attempts,
            "completions": completions,
        }
        if reconciled != expected:
            errors.append(f"{name}: request plus unattributed counters differ from process totals")
        if tier.get("status") == "not-observed" and any(expected.values()):
            errors.append(f"{name}: not-observed tier has nonzero counters")
        tier_results[name] = {"process": expected, "requestPlusUnattributed": reconciled}

    if sum(int(value) for value in per_tier_attempts.values()) != int(accounting.get("nativeOpcodeAttempts", -1)):
        errors.append("aggregate native opcode attempts differ from per-tier totals")
    if sum(int(value) for value in per_tier_completions.values()) != int(accounting.get("nativeOpcodeCompletions", -1)):
        errors.append("aggregate native opcode completions differ from per-tier totals")

    reconciliation = report.get("requestTierEventAttribution", {})
    if reconciliation.get("processReconciliation") != "passed":
        errors.append("producer request-tier process reconciliation is not passed")
    if errors:
        raise ValueError("; ".join(errors))

    return {
        "lane": lane,
        "processId": report["processId"],
        "requestEventCount": len(rows),
        "tiers": tier_results,
        "aggregateNativeOpcodeAttempts": int(accounting["nativeOpcodeAttempts"]),
        "aggregateNativeOpcodeCompletions": int(accounting["nativeOpcodeCompletions"]),
        "costSha256": expected_cost_sha,
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--lane", action="append", required=True, metavar="NAME=DIR",
        help="lane evidence directory containing tier-observations.json and cost.json",
    )
    args = parser.parse_args()
    inputs: dict[str, Path] = {}
    for item in args.lane:
        if "=" not in item:
            parser.error(f"invalid lane argument: {item!r}")
        name, directory = item.split("=", 1)
        if name not in LANES or name in inputs:
            parser.error(f"unexpected or duplicate lane name: {name!r}")
        inputs[name] = Path(directory)
    if set(inputs) != set(LANES):
        parser.error("exactly the source, program, and aot lanes are required")
    try:
        results = [reconcile_lane(name, inputs[name]) for name in LANES]
    except (OSError, json.JSONDecodeError, KeyError, TypeError, ValueError) as error:
        print(f"FAIL: {error}", file=sys.stderr)
        return 1
    print(json.dumps({"status": "passed", "lanes": results}, indent=2, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

#!/usr/bin/env python3
"""Reconcile trace counters in retained current-producer lane evidence."""

from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import sys
from typing import Any


def _read_json(path: Path) -> dict[str, Any]:
    value = json.loads(path.read_text(encoding="utf-8"))
    if not isinstance(value, dict):
        raise ValueError(f"{path}: expected a JSON object")
    return value


def _sum_field(rows: list[dict[str, Any]], key: str) -> int:
    return sum(int(row.get(key, 0)) for row in rows)


def _sum_reason_maps(rows: list[dict[str, Any]], key: str) -> dict[str, int]:
    result: dict[str, int] = {}
    for row in rows:
        reasons = row.get(key, {})
        if not isinstance(reasons, dict):
            raise ValueError(f"{key}: expected a reason-count object")
        for reason, count in reasons.items():
            result[str(reason)] = result.get(str(reason), 0) + int(count)
    return {key: value for key, value in sorted(result.items()) if value}


def _reason_map(value: Any, label: str) -> dict[str, int]:
    if not isinstance(value, dict):
        raise ValueError(f"{label}: expected a reason-count object")
    return {str(key): int(count) for key, count in sorted(value.items()) if int(count)}


def reconcile_lane(lane: str, root: Path) -> dict[str, Any]:
    tier_path = root / "tier-observations.json"
    cost_path = root / "cost.json"
    tier = _read_json(tier_path)
    cost = _read_json(cost_path)
    errors: list[str] = []

    if tier.get("lane") != lane:
        errors.append(f"lane label is {tier.get('lane')!r}, expected {lane!r}")
    if tier.get("processId") != cost.get("processId"):
        errors.append("tier observations and cost report have different process IDs")
    cost_sha = tier.get("evidenceSha256", {}).get("cost.json")
    if cost_sha != hashlib.sha256(cost_path.read_bytes()).hexdigest():
        errors.append("tier-observations cost.json digest does not match the retained cost report")

    trace = tier.get("tiers", {}).get("trace", {})
    accounting = tier.get("tiers", {}).get("accounting", {})
    if trace.get("attemptUnit") != "trace-entry":
        errors.append(f"unexpected trace attempt unit: {trace.get('attemptUnit')!r}")
    if trace.get("instructionUnit") != "completed-trace-opcodes":
        errors.append(f"unexpected trace instruction unit: {trace.get('instructionUnit')!r}")
    if trace.get("completionUnit") != "successful-trace-opcode-commits":
        errors.append(f"unexpected trace completion unit: {trace.get('completionUnit')!r}")

    process = {
        "attempts": int(trace.get("attempts", 0)),
        "instructions": int(trace.get("instructions", 0)),
        "opcodeAttempts": int(trace.get("opcodeAttempts", 0)),
        "completedInstructions": int(trace.get("completedInstructions", 0)),
        "exits": int(trace.get("exits", 0)),
    }
    if process["attempts"] == 0:
        errors.append("trace workload produced no trace-entry attempts")
    if process["attempts"] != process["exits"]:
        errors.append("process trace attempts and exits differ")
    if process["instructions"] != process["completedInstructions"]:
        errors.append("process trace instructions and committed completions differ")
    if process["opcodeAttempts"] != process["completedInstructions"]:
        errors.append("process trace opcode attempts and committed completions differ")

    functions = tier.get("functions", [])
    function_totals = {
        "attempts": _sum_field(functions, "nativeTraceAttempts"),
        "instructions": _sum_field(functions, "nativeTraceInstructions"),
        "exits": _sum_field(functions, "nativeTraceExits"),
    }
    for key in function_totals:
        if function_totals[key] != process[key]:
            errors.append(f"function-attributed trace {key} do not reconcile with process totals")

    event = cost.get("requestTierEventAttribution", {})
    if event.get("incomplete") is not False:
        errors.append("request tier-event attribution is incomplete")
    if event.get("evictedAggregateIncomplete") is not False:
        errors.append("evicted request tier-event aggregate is incomplete")
    rows = event.get("entries", [])
    unattributed = event.get("unattributed", {})
    evicted = event.get("evicted", {})
    for key, event_key in (
        ("attempts", "traceAttempts"),
        ("instructions", "traceCompletedInstructions"),
        ("exits", "traceExits"),
    ):
        event_total = (
            _sum_field(rows, event_key)
            + int(unattributed.get(event_key, 0))
            + int(evicted.get(event_key, 0))
        )
        if event_total != process[key]:
            errors.append(f"request plus unattributed trace {key} do not reconcile with process totals")

    process_reasons = _reason_map(accounting.get("traceExitReasons"), "process trace exit reasons")
    event_reasons = _sum_reason_maps(rows, "traceExitReasons")
    event_reasons = _sum_reason_maps(
        [{"traceExitReasons": event_reasons}, {"traceExitReasons": unattributed.get("traceExitReasons", {})},
         {"traceExitReasons": evicted.get("traceExitReasons", {})}],
        "traceExitReasons",
    )
    if process_reasons != event_reasons:
        errors.append("request plus unattributed trace exit reasons do not reconcile with process totals")
    if sum(process_reasons.values()) != process["exits"]:
        errors.append("process trace exit-reason counts do not sum to process exits")

    reconciliation = tier.get("requestTierEventAttribution", {})
    for key in ("processReconciliation", "traceExitReasonsReconciliation"):
        if reconciliation.get(key) != "passed":
            errors.append(f"producer {key} is not passed")
    if errors:
        raise ValueError("; ".join(errors))

    return {
        "lane": lane,
        "processId": tier["processId"],
        "trace": process,
        "functionTotals": function_totals,
        "requestEventCount": len(rows),
        "unattributed": {
            "attempts": int(unattributed.get("traceAttempts", 0)),
            "instructions": int(unattributed.get("traceCompletedInstructions", 0)),
            "exits": int(unattributed.get("traceExits", 0)),
        },
        "traceExitReasons": process_reasons,
        "costSha256": cost_sha,
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--lane",
        action="append",
        required=True,
        metavar="NAME=DIR",
        help="lane evidence directory containing tier-observations.json and cost.json",
    )
    args = parser.parse_args()
    if len(args.lane) != 3:
        parser.error("exactly three independent lanes are required: source, program, aot")

    inputs: dict[str, Path] = {}
    for item in args.lane:
        if "=" not in item:
            parser.error(f"invalid lane argument: {item!r}")
        name, directory = item.split("=", 1)
        if name not in {"source", "program", "aot"} or name in inputs:
            parser.error(f"unexpected or duplicate lane name: {name!r}")
        inputs[name] = Path(directory)
    if set(inputs) != {"source", "program", "aot"}:
        parser.error("the three lanes must be source, program, and aot")

    try:
        results = [reconcile_lane(name, inputs[name]) for name in ("source", "program", "aot")]
    except (OSError, json.JSONDecodeError, KeyError, TypeError, ValueError) as error:
        print(f"FAIL: {error}", file=sys.stderr)
        return 1
    print(json.dumps({"status": "passed", "lanes": results}, indent=2, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

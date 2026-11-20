#!/usr/bin/env python3
"""Reconcile promotion trigger counts in retained current-producer evidence."""

from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import sys
from typing import Any


LANES = ("source", "program", "aot")


def read_json(path: Path) -> dict[str, Any]:
    value = json.loads(path.read_text(encoding="utf-8"))
    if not isinstance(value, dict):
        raise ValueError(f"{path}: expected a JSON object")
    return value


def normalized_counts(value: Any, label: str) -> dict[str, int]:
    if not isinstance(value, dict):
        raise ValueError(f"{label}: expected an event-count object")
    return {str(name): int(count) for name, count in sorted(value.items()) if int(count)}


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
    if report.get("evidenceSha256", {}).get("cost.json") != hashlib.sha256(cost_path.read_bytes()).hexdigest():
        errors.append("tier-observations cost.json digest does not match the retained cost report")

    event = cost.get("requestTierEventAttribution", {})
    if event.get("incomplete") is not False or int(event.get("droppedEntries", -1)) != 0:
        errors.append("request tier-event attribution is incomplete or dropped entries")
    if event.get("evictedAggregateIncomplete") is not False:
        errors.append("evicted request tier-event aggregate is incomplete")
    rows = event.get("entries", [])
    unattributed = event.get("unattributed", {}).get("promotionEvents", {})
    evicted = event.get("evicted", {}).get("promotionEvents", {})
    process = event.get("processPromotionEvents", {})
    keys = set(process) | set(unattributed) | set(evicted)
    for row in rows:
        keys.update((row.get("promotionEvents") or {}).keys())
    attributed = {
        key: sum(int((row.get("promotionEvents") or {}).get(key, 0)) for row in rows)
             + int(unattributed.get(key, 0)) + int(evicted.get(key, 0))
        for key in sorted(keys)
    }
    if normalized_counts(process, "process promotion events") != normalized_counts(attributed, "attributed promotion events"):
        errors.append("request plus unattributed promotion triggers do not reconcile with process totals")

    reconciliation = report.get("requestTierEventAttribution", {})
    for key in ("processReconciliation", "promotionEventsReconciliation", "functionPromotionEventsReconciliation"):
        if reconciliation.get(key) != "passed":
            errors.append(f"producer {key} is not passed")
    if not any(normalized_counts(process, "process promotion events").values()):
        errors.append("workload produced no promotion trigger events")
    if errors:
        raise ValueError("; ".join(errors))
    return {
        "lane": lane,
        "processId": report["processId"],
        "requestEventCount": len(rows),
        "processPromotionEvents": normalized_counts(process, "process promotion events"),
        "requestPlusUnattributedPromotionEvents": normalized_counts(attributed, "attributed promotion events"),
        "costSha256": report["evidenceSha256"]["cost.json"],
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

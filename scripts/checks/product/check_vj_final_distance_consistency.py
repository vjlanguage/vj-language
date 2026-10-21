#!/usr/bin/env python3
"""Validate the non-estimating final-distance progress report."""
from __future__ import annotations

import argparse
import json
from pathlib import Path
from collections.abc import Mapping


def validate(report: dict) -> list[str]:
    errors: list[str] = []
    strict = report.get("strictFinalUnits")
    if not isinstance(strict, dict):
        return ["strictFinalUnits is missing"]
    total = strict.get("total")
    complete = strict.get("complete")
    remaining = strict.get("remaining")
    if not all(isinstance(value, int) and not isinstance(value, bool)
               for value in (total, complete, remaining)):
        errors.append("strictFinalUnits counts must be integers")
    elif total < 0 or complete < 0 or remaining < 0 or complete > total:
        errors.append("strictFinalUnits counts must be non-negative and bounded")
    elif remaining != total - complete:
        errors.append("strictFinalUnits counts do not add up")

    q = report.get("quantitativeInterpretation", {})
    if not isinstance(q, Mapping):
        return errors + ["quantitativeInterpretation must be an object"]
    counts = q.get("acceptanceUnitStatusCounts", {})
    if not isinstance(counts, Mapping):
        errors.append("acceptanceUnitStatusCounts is missing")
    else:
        if set(counts) != {"scoped-pass", "partial", "open"}:
            errors.append("acceptance-unit status keys are not exactly scoped-pass/partial/open")
        scoped = counts.get("scoped-pass", 0)
        partial = counts.get("partial", 0)
        opened = counts.get("open", 0)
        if not all(isinstance(value, int) and not isinstance(value, bool)
                   for value in (scoped, partial, opened)):
            errors.append("acceptance-unit counts must be integers")
        elif any(value < 0 for value in (scoped, partial, opened)):
            errors.append("acceptance-unit counts must be non-negative")
        elif sum((scoped, partial, opened)) != total:
            errors.append("acceptance-unit counts do not match strict total")
        expected = f"{scoped} scoped-pass, {partial} partial, {opened} open"
        distance = q.get("distanceMethod", {})
        if not isinstance(distance, Mapping):
            errors.append("distanceMethod must be an object")
        elif distance.get("statusDistribution") != expected:
            errors.append("distanceMethod statusDistribution is stale or inconsistent")

    axes = q.get("progressAxes", {})
    if not isinstance(axes, Mapping):
        errors.append("progressAxes must be an object")
        axes = {}
    hard = axes.get("hardFinalAcceptance", {})
    if not isinstance(hard, Mapping):
        errors.append("hardFinalAcceptance must be an object")
        hard = {}
    if hard.get("closedUnits") != complete or hard.get("remainingUnits") != remaining:
        errors.append("progressAxes hard-final counts disagree with strictFinalUnits")
    if "percent" in hard and hard["percent"] != "0%" and complete == 0:
        errors.append("zero completed units must report 0% hard progress")

    if not isinstance(q.get("nonWeightedProgressRule"), str):
        errors.append("nonWeightedProgressRule is missing")
    return errors


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("report", type=Path)
    args = parser.parse_args()
    try:
        report = json.loads(args.report.read_text())
    except (OSError, ValueError) as exc:
        print(f"ERROR: cannot read report: {exc}")
        return 2
    if not isinstance(report, dict):
        print("ERROR: report root must be an object")
        return 1
    errors = validate(report)
    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1
    print("PASS: final-distance report is internally consistent")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

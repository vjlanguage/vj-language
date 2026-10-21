#!/usr/bin/env python3
"""Audit producer provenance in the final-distance report."""
from __future__ import annotations

import argparse
import json
import re
from pathlib import Path
from typing import Any


def walk(value: Any, path: str = "$"):
    if isinstance(value, dict):
        for key, child in value.items():
            yield from walk(child, f"{path}.{key}")
    elif isinstance(value, list):
        for index, child in enumerate(value):
            yield from walk(child, f"{path}[{index}]")
    else:
        yield path, value


def audit(report: dict, current_hash: str) -> dict:
    current_prefix = current_hash[:8]
    entries = []
    for path, value in walk(report):
        if path.endswith(".producerSha256") and isinstance(value, str):
            if re.fullmatch(r"[0-9a-f]{64}", value) is None:
                entries.append({"path": path, "producerSha256": value,
                                "classification": "invalid"})
            else:
                entries.append({"path": path, "producerSha256": value,
                                "classification": "current" if value == current_hash else "historical"})
        elif isinstance(value, str):
            match = re.search(r"current-producer-([0-9a-f]{3,64})", value)
            if match:
                prefix = match.group(1)
                entries.append({"path": path, "archive": value,
                                "classification": "current" if current_hash.startswith(prefix)
                                else "historical"})
    return {
        "schema": "vj-progress-provenance/v1",
        "currentProducerSha256": current_hash,
        "currentProducerPrefix": current_prefix,
        "entries": entries,
        "counts": {
            "current": sum(item["classification"] == "current" for item in entries),
            "historical": sum(item["classification"] == "historical" for item in entries),
            "invalid": sum(item["classification"] == "invalid" for item in entries),
            "audited": len(entries),
        },
        "rule": "Only entries classified current may support current-producer acceptance; historical entries remain evidence but cannot be relabelled.",
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("report", type=Path)
    parser.add_argument("--producer-sha256", required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    try:
        report = json.loads(args.report.read_text())
    except (OSError, ValueError) as exc:
        print(f"ERROR: cannot read report: {exc}")
        return 2
    if (not isinstance(report, dict) or
            re.fullmatch(r"[0-9a-f]{64}", args.producer_sha256) is None):
        print("ERROR: report must be an object and producer hash must be 64 hex characters")
        return 1
    result = audit(report, args.producer_sha256)
    if result["counts"]["audited"] == 0 or result["counts"]["invalid"]:
        print("ERROR: report has no valid producer identities or contains invalid identities")
        return 1
    args.output.write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps(result["counts"], sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

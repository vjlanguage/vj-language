#!/usr/bin/env python3
"""Enforce the released VJ introspection metadata budget policy."""

from __future__ import annotations

import json
from pathlib import Path
import subprocess
import sys


METADATA_BUDGET_BYTES = {
    "minimal": 8 * 1024,
    "standard": 128 * 1024,
    "full": 192 * 1024,
}
MAX_BUILD_SECONDS = 10.0
MAX_INSPECT_SECONDS = 2.0


def main() -> int:
    root = Path(__file__).resolve().parents[3]
    measurement = subprocess.run(
        [sys.executable, str(root / "scripts/benchmarks/measure_vj_introspection_profiles.py")],
        cwd=root,
        text=True,
        capture_output=True,
        check=False,
    )
    if measurement.returncode != 0:
        print(measurement.stdout, end="")
        print(measurement.stderr, end="", file=sys.stderr)
        return measurement.returncode

    report = json.loads(measurement.stdout)
    errors: list[str] = []
    for profile in report["profiles"]:
        name = profile["profile"]
        inspection = profile["metadataInspection"]
        metadata_bytes = next(
            int(line.split(":", 1)[1].strip())
            for line in inspection
            if line.startswith("bytes:")
        )
        if metadata_bytes > METADATA_BUDGET_BYTES[name]:
            errors.append(
                f"{name} metadata {metadata_bytes} > budget {METADATA_BUDGET_BYTES[name]}"
            )
        if profile["buildSeconds"] > MAX_BUILD_SECONDS:
            errors.append(f"{name} build validation exceeded {MAX_BUILD_SECONDS}s")
        if profile["inspectSeconds"] > MAX_INSPECT_SECONDS:
            errors.append(f"{name} inspection exceeded {MAX_INSPECT_SECONDS}s")

    result = {
        "policy": {
            "metadataBytes": METADATA_BUDGET_BYTES,
            "maxBuildSeconds": MAX_BUILD_SECONDS,
            "maxInspectSeconds": MAX_INSPECT_SECONDS,
        },
        "profiles": report["profiles"],
        "pass": not errors,
        "errors": errors,
    }
    print(json.dumps(result, indent=2))
    return 1 if errors else 0


if __name__ == "__main__":
    raise SystemExit(main())

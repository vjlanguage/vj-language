#!/usr/bin/env python3
"""Verify opt-in hot-function candidate telemetry without claiming tiering."""

from __future__ import annotations

import os
from pathlib import Path
import re
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[3]
FIXTURE = ROOT / "tests/fixtures/vmTierTelemetryWorkload.vj"


def main() -> int:
    artifact_root = os.environ.get("VJ_ARTIFACT_ROOT")
    if not artifact_root:
        raise RuntimeError("VJ_ARTIFACT_ROOT is required")
    binary = Path(artifact_root) / "bin/vj"
    with tempfile.TemporaryDirectory(prefix="vj-tier-telemetry-") as directory:
        report = Path(directory) / "tier-profile.txt"
        environment = os.environ.copy()
        environment["VJ_RUN_CACHE"] = "0"
        environment["VJ_VM_TIER_PROFILE_FILE"] = str(report)
        result = subprocess.run(
            [str(binary), "run", str(FIXTURE)], cwd=ROOT, env=environment,
            text=True, capture_output=True, check=False,
        )
        if result.returncode != 0:
            raise RuntimeError(f"tier telemetry fixture failed:\n{result.stdout}\n{result.stderr}")
        text = report.read_text(encoding="utf-8")
        if "Tier Candidates (calls >= 1000):" not in text:
            raise RuntimeError("tier candidate section is missing")
        match = re.search(r"^\s+hotStep calls=(\d+)$", text, re.MULTILINE)
        if not match or int(match.group(1)) < 5000:
            raise RuntimeError("hotStep did not cross the tier candidate threshold")

    print("verified opt-in tier-selection telemetry (hotStep >= 5000 calls)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

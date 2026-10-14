#!/usr/bin/env python3
"""Verify real source-to-retained-IR-to-VM native tier promotion."""

from __future__ import annotations

import json
import os
from pathlib import Path
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[3]
FIXTURE = ROOT / "tests/fixtures/nativeTierPromotionWorkload.vj"


def matches_function(event: dict[str, object], local_name: str) -> bool:
    recorded = event.get("function")
    return isinstance(recorded, str) and (
        recorded == local_name or recorded.endswith(f"::{local_name}")
    )


def main() -> int:
    artifact_root = os.environ.get("VJ_ARTIFACT_ROOT")
    if not artifact_root:
        raise RuntimeError("VJ_ARTIFACT_ROOT is required")
    binary = Path(artifact_root) / "bin/vj"

    with tempfile.TemporaryDirectory(prefix="vj-native-tier-") as directory:
        temporary = Path(directory)
        trace = temporary / "native-tier.jsonl"
        environment = os.environ.copy()
        environment["VJ_RUN_CACHE_DIR"] = str(temporary / "run-cache")
        environment["VJ_VM_NATIVE_TIER"] = "1"
        # Isolate the native tier-up contract. The baseline tier has a separate
        # promotion path and can consume the hot function before this checker
        # observes native-tier scheduling and activation.
        environment["VJ_VM_BASELINE_TIER"] = "0"
        environment["VJ_RUN_USE_ADJACENT_ARTIFACT"] = "0"
        environment["VJ_VM_NATIVE_TIER_TRACE_FILE"] = str(trace)
        result = subprocess.run(
            [str(binary), "run", str(FIXTURE)],
            cwd=ROOT,
            env=environment,
            text=True,
            capture_output=True,
            check=False,
        )
        if result.returncode != 0:
            raise RuntimeError(f"native tier fixture failed:\n{result.stdout}\n{result.stderr}")
        source_ir_path_observed = (
            "Phase 3: Generating IR" in result.stdout
            or "Phase 2c: Materializing entry from installed module pack..." in result.stdout
        )
        if not source_ir_path_observed:
            raise RuntimeError("fixture did not exercise retained-IR source execution")
        if not trace.exists():
            raise RuntimeError("native tier promotion trace was not produced")

        events = [json.loads(line) for line in trace.read_text(encoding="utf-8").splitlines()]
        promotions = [event for event in events if event.get("event") == "promotion"]
        if not any(
            matches_function(event, "hotValue")
            and event.get("invocations") == 1000
            and event.get("tier_activations") == 1
            and event.get("success") is True
            for event in promotions
        ):
            raise RuntimeError(f"successful hotValue promotion was not observed: {events!r}")
        rejections = [event for event in events if event.get("event") == "rejected"]
        if not any(
            matches_function(event, "managedValue")
            and event.get("invocations") == 1000
            and event.get("reason") == "managed_return_type"
            for event in rejections
        ):
            raise RuntimeError(
                f"managedValue eligibility rejection was not observed: {events!r}"
            )

    print(
        "verified real VM native-tier promotion and managed-ABI rejection "
        "telemetry (1000 calls)"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

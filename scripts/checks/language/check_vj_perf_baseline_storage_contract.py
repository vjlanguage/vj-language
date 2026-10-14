#!/usr/bin/env python3
"""Check the bounded LT-026.2 perf baseline storage contract and seed JSON."""

from pathlib import Path
import json
import sys

ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-perf-baseline-storage-2026-07-30.md"
METRICS = ROOT / "docs/plan/vj-language-perf-regression-metrics-2026-07-30.md"
BASELINE = ROOT / "benchmarks/product/perf_baseline_v1.json"
SCHEMA = "vj.perf.product.baseline.v1"
LANES = ("server", "game", "tool")
GATE_METRICS = ("vm_run_real_s", "native_run_real_s")
RECORD_METRICS = ("vm_run_real_s", "native_run_real_s", "native_build_real_s")


def main() -> int:
    errors: list[str] = []
    if not CONTRACT.is_file():
        print("ERROR: missing 026.2 contract document")
        return 1

    text = CONTRACT.read_text(encoding="utf-8")
    for path, label in ((METRICS, "026.1 metrics"), (BASELINE, "seed baseline JSON")):
        if not path.is_file():
            errors.append(f"missing {label}")

    for phrase in (
        "VJLANG-LT-026.2",
        "026.1",
        "026.3",
        "026.4",
        "026.5",
        "FOUNDATION-012",
        SCHEMA,
        "benchmarks/product/perf_baseline_v1.json",
        "deltaAbs",
        "deltaPct",
        "gateable",
        "vm_run_real_s",
        "native_run_real_s",
        "comparison",
        "Forbidden",
        "baseline.json",
    ):
        if phrase not in text:
            errors.append(f"contract missing: {phrase}")

    try:
        data = json.loads(BASELINE.read_text(encoding="utf-8"))
    except Exception as exc:  # noqa: BLE001
        print(f"ERROR: baseline JSON parse failed: {exc}")
        return 1

    if data.get("schema") != SCHEMA:
        errors.append(f"baseline schema must be {SCHEMA}")
    env = data.get("environment") or {}
    for key in ("hostOs", "hostArch", "buildMode", "vjVersion"):
        if key not in env:
            errors.append(f"baseline environment missing {key}")

    lanes = data.get("lanes") or []
    found = {entry.get("lane") for entry in lanes if isinstance(entry, dict)}
    for lane in LANES:
        if lane not in found:
            errors.append(f"baseline missing lane {lane}")

    for entry in lanes:
        if not isinstance(entry, dict):
            errors.append("lane entry must be object")
            continue
        lane = entry.get("lane")
        bench = entry.get("benchmark") or ""
        metrics = entry.get("metrics") or {}
        if not bench.startswith("benchmarks/product/") or not bench.endswith(".vj"):
            errors.append(f"lane {lane}: bad benchmark path {bench}")
        if not (ROOT / bench).is_file():
            errors.append(f"lane {lane}: benchmark file missing: {bench}")
        for metric in RECORD_METRICS:
            if metric not in metrics:
                errors.append(f"lane {lane}: missing metric {metric}")
            elif not isinstance(metrics[metric], (int, float)) or metrics[metric] < 0:
                errors.append(f"lane {lane}: metric {metric} must be non-negative number")
        for metric in GATE_METRICS:
            if metric in metrics and metrics[metric] <= 0:
                errors.append(f"lane {lane}: gateable metric {metric} must be > 0")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ perf 026.2: baseline schema v1 defined")
    print("VJ perf 026.2: seed JSON has server/game/tool lanes")
    print("VJ perf 026.2: comparison fields documented")
    return 0


if __name__ == "__main__":
    sys.exit(main())

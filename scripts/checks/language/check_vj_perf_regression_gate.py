#!/usr/bin/env python3
"""LT-026.4 local/CI product-lane performance regression gate."""

from __future__ import annotations

import argparse
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
BASELINE = ROOT / "benchmarks/product/perf_baseline_v1.json"
CONTRACT = ROOT / "docs/plan/vj-language-perf-regression-gate-integration-2026-07-30.md"
GATEABLE = frozenset({"vm_run_real_s", "native_run_real_s"})
OBSERVE_ONLY = frozenset({"native_build_real_s", "native_run_cold_real_s"})
LANES = ("server", "game", "tool")

CONTRACT_CHECKS = (
    "scripts/checks/language/check_vj_perf_regression_metrics_contract.py",
    "scripts/checks/language/check_vj_perf_baseline_storage_contract.py",
    "scripts/checks/language/check_vj_perf_variation_policy_contract.py",
    "scripts/checks/language/check_vj_perf_claim_wall_contract.py",
)


def env_matches(baseline_env: dict, candidate_env: dict) -> bool:
    for key in ("hostOs", "hostArch", "buildMode"):
        if baseline_env.get(key) != candidate_env.get(key):
            return False
    return True


def verdict(metric: str, baseline: float, candidate: float, env_ok: bool) -> str:
    if metric in OBSERVE_ONLY or metric not in GATEABLE:
        return "observe"
    if not env_ok:
        return "observe"
    if candidate <= baseline:
        return "pass"
    if baseline <= 0.05 or candidate <= 0.05:
        return "fail" if candidate > baseline + 0.05 else "pass"
    limit = baseline + max(baseline, 0.05)
    return "fail" if candidate > limit else "pass"


def load_baseline(path: Path) -> dict:
    data = json.loads(path.read_text(encoding="utf-8"))
    if data.get("schema") != "vj.perf.product.baseline.v1":
        raise ValueError(f"unsupported schema in {path}")
    return data


def lane_map(doc: dict) -> dict[str, dict]:
    out: dict[str, dict] = {}
    for entry in doc.get("lanes") or []:
        if isinstance(entry, dict) and entry.get("lane"):
            out[str(entry["lane"])] = entry
    return out


def compare(baseline: dict, candidate: dict) -> tuple[list[str], int]:
    """Return (log lines, fail_count)."""
    lines: list[str] = []
    fails = 0
    env_ok = env_matches(baseline.get("environment") or {}, candidate.get("environment") or {})
    if not env_ok:
        lines.append("ENV: mismatch → gateable metrics demoted to observe")

    base_lanes = lane_map(baseline)
    cand_lanes = lane_map(candidate)
    for lane in LANES:
        if lane not in base_lanes:
            lines.append(f"ERROR: baseline missing lane {lane}")
            fails += 1
            continue
        if lane not in cand_lanes:
            lines.append(f"ERROR: candidate missing lane {lane}")
            fails += 1
            continue
        b_metrics = base_lanes[lane].get("metrics") or {}
        c_metrics = cand_lanes[lane].get("metrics") or {}
        for metric in sorted(GATEABLE | OBSERVE_ONLY):
            if metric not in b_metrics:
                if metric in GATEABLE:
                    lines.append(f"ERROR: {lane}.{metric} missing in baseline")
                    fails += 1
                continue
            if metric not in c_metrics:
                if metric in GATEABLE:
                    lines.append(f"ERROR: {lane}.{metric} missing in candidate")
                    fails += 1
                continue
            b = float(b_metrics[metric])
            c = float(c_metrics[metric])
            v = verdict(metric, b, c, env_ok)
            delta = c - b
            lines.append(
                f"{lane}.{metric}: baseline={b:.4f} candidate={c:.4f} "
                f"deltaAbs={delta:+.4f} verdict={v}"
            )
            if v == "fail":
                fails += 1
    return lines, fails


def run_contract_checks() -> int:
    for rel in CONTRACT_CHECKS:
        script = ROOT / rel
        print(f"RUN {rel}")
        proc = subprocess.run([sys.executable, str(script)], cwd=str(ROOT))
        if proc.returncode != 0:
            print(f"ERROR: contract check failed: {rel}")
            return proc.returncode
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--candidate",
        type=Path,
        help="Candidate baseline JSON to compare (default: self-compare seed baseline)",
    )
    args = parser.parse_args()

    errors: list[str] = []
    if not CONTRACT.is_file():
        errors.append("missing 026.4 integration contract")
    else:
        text = CONTRACT.read_text(encoding="utf-8")
        for phrase in (
            "VJLANG-LT-026.4",
            "026.1",
            "026.2",
            "026.3",
            "026.5",
            "check_vj_perf_regression_gate.py",
            "check-vj-product-perf-gate",
            "self-compare",
            "--candidate",
            "Forbidden",
        ):
            if phrase not in text:
                errors.append(f"026.4 contract missing: {phrase}")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    rc = run_contract_checks()
    if rc != 0:
        return rc

    try:
        baseline = load_baseline(BASELINE)
        candidate_path = args.candidate if args.candidate else BASELINE
        candidate = load_baseline(candidate_path.resolve() if args.candidate else BASELINE)
    except Exception as exc:  # noqa: BLE001
        print(f"ERROR: {exc}")
        return 1

    mode = "candidate" if args.candidate else "self-compare"
    print(f"COMPARE mode={mode} baseline={BASELINE}")
    lines, fails = compare(baseline, candidate)
    for line in lines:
        print(line)

    if fails:
        print(f"VJ product perf gate FAILED ({fails} error/fail rows)")
        return 1

    print("VJ product perf gate PASSED (contracts + compare)")
    return 0


if __name__ == "__main__":
    sys.exit(main())

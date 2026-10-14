#!/usr/bin/env python3
"""Check LT-026.3 variation policy and evaluate synthetic verdict cases."""

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-perf-variation-policy-2026-07-30.md"
STORAGE = ROOT / "docs/plan/vj-language-perf-baseline-storage-2026-07-30.md"
METRICS = ROOT / "docs/plan/vj-language-perf-regression-metrics-2026-07-30.md"

GATEABLE = frozenset({"vm_run_real_s", "native_run_real_s"})
OBSERVE_ONLY = frozenset({"native_build_real_s", "native_run_cold_real_s"})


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


def main() -> int:
    errors: list[str] = []
    if not CONTRACT.is_file():
        print("ERROR: missing 026.3 contract")
        return 1

    text = CONTRACT.read_text(encoding="utf-8")
    for path, label in ((STORAGE, "026.2"), (METRICS, "026.1")):
        if not path.is_file():
            errors.append(f"missing {label}")

    for phrase in (
        "VJLANG-LT-026.3",
        "026.1",
        "026.2",
        "026.4",
        "026.5",
        "FOUNDATION-012",
        "022.5",
        "vm_run_real_s",
        "native_run_real_s",
        "native_run_cold_real_s",
        "0.05",
        "+100%",
        "Startup floor",
        "Warm band",
        "observe",
        "Forbidden",
        "hard-real-time",
    ):
        if phrase not in text:
            errors.append(f"contract missing: {phrase}")

    env_ok = {"hostOs": "Darwin", "hostArch": "arm64", "buildMode": "debug"}
    env_bad = {"hostOs": "Linux", "hostArch": "arm64", "buildMode": "debug"}

    cases = (
        ("improve", "vm_run_real_s", 0.04, 0.03, True, "pass"),
        ("floor_ok", "vm_run_real_s", 0.04, 0.08, True, "pass"),  # +0.04 <= 0.05
        ("floor_fail", "vm_run_real_s", 0.04, 0.10, True, "fail"),  # +0.06 > 0.05
        ("warm_ok", "native_run_real_s", 0.20, 0.35, True, "pass"),  # +0.15 < max(0.20,0.05)=0.20
        ("warm_fail", "native_run_real_s", 0.20, 0.45, True, "fail"),  # +0.25 > 0.20
        ("cold_observe", "native_run_cold_real_s", 0.46, 2.0, True, "observe"),
        ("build_observe", "native_build_real_s", 0.15, 1.0, True, "observe"),
        ("env_observe", "vm_run_real_s", 0.04, 1.0, False, "observe"),
    )

    for name, metric, baseline, candidate, ok, expected in cases:
        got = verdict(metric, baseline, candidate, ok)
        if got != expected:
            errors.append(f"case {name}: expected {expected}, got {got}")

    if not env_matches(env_ok, env_ok):
        errors.append("env_matches self failed")
    if env_matches(env_ok, env_bad):
        errors.append("env_matches should reject hostOs mismatch")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ perf 026.3: variation policy documented")
    print("VJ perf 026.3: synthetic verdict cases passed")
    print("VJ perf 026.3: cold/build always observe; warm band +100%/0.05s")
    return 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Compare packaged-bytecode interpreter and baseline-tier execution."""

from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import statistics
import subprocess
import tempfile
import time


ROOT = Path(__file__).resolve().parents[2]
DEFAULT_FIXTURE = ROOT / "tests/fixtures/baselineTierBenchmarkWorkload.vj"


def run(binary: Path, artifact: Path, baseline: bool,
        inline: bool | None = None, trace_path: Path | None = None) -> float:
    environment = os.environ.copy()
    environment["VJ_VM_NATIVE_TIER"] = "0"
    environment["VJ_VM_BASELINE_TIER"] = "1" if baseline else "0"
    if inline is None:
        environment.pop("VJ_VM_BASELINE_INLINE", None)
    else:
        environment["VJ_VM_BASELINE_INLINE"] = "1" if inline else "0"
    if trace_path is None:
        environment.pop("VJ_VM_BASELINE_TIER_TRACE_FILE", None)
    else:
        environment["VJ_VM_BASELINE_TIER_TRACE_FILE"] = str(trace_path)
    start = time.perf_counter_ns()
    result = subprocess.run(
        [str(binary), "run", str(artifact)],
        cwd=ROOT,
        env=environment,
        text=True,
        capture_output=True,
        check=False,
    )
    elapsed_ms = (time.perf_counter_ns() - start) / 1_000_000
    if result.returncode != 0:
        raise RuntimeError(f"baseline benchmark failed:\n{result.stdout}\n{result.stderr}")
    return elapsed_ms


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--iterations", type=int, default=5)
    parser.add_argument("--fixture", type=Path, default=DEFAULT_FIXTURE)
    parser.add_argument("--output", type=Path)
    parser.add_argument(
        "--compare-inline",
        action="store_true",
        help="compare baseline dynamic calls with feedback-guided inlining disabled/enabled",
    )
    parser.add_argument(
        "--trace-tier-events",
        action="store_true",
        help="include one baseline-tier event trace for each compared mode",
    )
    args = parser.parse_args()
    if args.iterations < 1:
        raise SystemExit("--iterations must be positive")
    fixture = args.fixture.resolve()
    if not fixture.is_file():
        raise SystemExit(f"fixture does not exist: {fixture}")

    artifact_root = os.environ.get("VJ_ARTIFACT_ROOT")
    if not artifact_root:
        raise RuntimeError("VJ_ARTIFACT_ROOT is required")
    binary = Path(artifact_root) / "bin/vj"

    with tempfile.TemporaryDirectory(prefix="vj-baseline-tier-bench-") as directory:
        artifact = Path(directory) / "workload.vjbc"
        built = subprocess.run(
            [str(binary), "build", "--emit", "bytecode", str(fixture), "-o", str(artifact)],
            cwd=ROOT,
            text=True,
            capture_output=True,
            check=False,
        )
        if built.returncode != 0 or not artifact.is_file():
            raise RuntimeError(
                f"failed to build baseline benchmark artifact:\n{built.stdout}\n{built.stderr}"
            )

        if args.compare_inline:
            first_label = "genericDynamicCall"
            second_label = "feedbackInline"
            first_mode = (True, False)
            second_mode = (True, True)
            schema = "vj.baseline-tier-inline-benchmark.v1"
        else:
            first_label = "interpreter"
            second_label = "baselineTier"
            first_mode = (False, None)
            second_mode = (True, None)
            schema = "vj.baseline-tier-benchmark.v1"

        tier_events: dict[str, list[dict[str, object]]] = {}
        for label, mode in ((first_label, first_mode),
                            (second_label, second_mode)):
            trace_path = Path(directory) / f"{label}.jsonl"
            run(binary, artifact, *mode,
                trace_path=trace_path if args.trace_tier_events else None)
            if args.trace_tier_events:
                tier_events[label] = (
                    [
                        json.loads(line)
                        for line in trace_path.read_text(encoding="utf-8").splitlines()
                    ]
                    if trace_path.exists()
                    else []
                )
        first_samples: list[float] = []
        second_samples: list[float] = []
        paired_speedups: list[float] = []
        execution_order: list[str] = []
        for iteration in range(args.iterations):
            modes = ((first_label, first_mode), (second_label, second_mode))
            if iteration % 2 != 0:
                modes = tuple(reversed(modes))
            pair: dict[str, float] = {}
            for label, mode in modes:
                elapsed_ms = run(binary, artifact, *mode)
                pair[label] = elapsed_ms
                (first_samples if label == first_label else second_samples).append(elapsed_ms)
            paired_speedups.append(pair[first_label] / pair[second_label])
            execution_order.append(f"{modes[0][0]}-{modes[1][0]}")

    first_median = statistics.median(first_samples)
    second_median = statistics.median(second_samples)
    report = {
        "schema": schema,
        "fixture": str(fixture.relative_to(ROOT)),
        "iterations": args.iterations,
        "samples_ms": {first_label: first_samples, second_label: second_samples},
        "median_ms": {
            first_label: first_median,
            second_label: second_median,
        },
        "speedup": first_median / second_median,
        "paired_speedups": paired_speedups,
        "paired_speedup_median": statistics.median(paired_speedups),
        "execution_order": execution_order,
        "tier_events": tier_events,
        "formatter": "independent-not-run",
    }
    if not args.compare_inline:
        report["baseline_speedup"] = first_median / second_median
    rendered = json.dumps(report, indent=2) + "\n"
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(rendered, encoding="utf-8")
    print(rendered, end="")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

#!/usr/bin/env python3
"""Measure the opt-in VJ native tier against the interpreter on one workload."""

from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import time


ROOT = Path(__file__).resolve().parents[2]
HOT_FIXTURE = ROOT / "tests/fixtures/nativeTierPromotionWorkload.vj"
COLD_FIXTURE = ROOT / "tests/fixtures/nativeTierColdWorkload.vj"
NODE_FIXTURE = ROOT / "tests/fixtures/nodeTierWorkload.js"


def run_once(
    binary: Path, fixture: Path, native_tier: bool, baseline_tier: bool | None = None
) -> tuple[
    float,
    str,
    list[dict[str, object]],
    list[dict[str, object]],
    dict[str, object],
]:
    with tempfile.TemporaryDirectory(prefix="vj-native-tier-bench-") as directory:
        temporary = Path(directory)
        environment = os.environ.copy()
        environment["VJ_RUN_CACHE_DIR"] = str(temporary / "run-cache")
        trace = temporary / "native-tier.jsonl"
        startup_trace = temporary / "startup.jsonl"
        stats_file = temporary / "vm-stats.json"
        environment["VJ_STARTUP_TRACE_FILE"] = str(startup_trace)
        environment["VJ_VM_STATS_FILE"] = str(stats_file)
        # Native-tier promotion must be measured from the requested source or
        # bytecode fixture. An adjacent linked image would bypass invocation
        # counting and make the steady-state acceptance gate meaningless.
        environment["VJ_RUN_USE_ADJACENT_ARTIFACT"] = "0"
        if native_tier:
            environment["VJ_VM_NATIVE_TIER"] = "1"
            # Keep the native-tier sample independent from the baseline tier;
            # otherwise baseline promotion can claim the hot function first
            # and the native steady-state sample is never produced.
            environment["VJ_VM_BASELINE_TIER"] = "0"
            environment["VJ_VM_NATIVE_TIER_TRACE_FILE"] = str(trace)
        else:
            environment["VJ_VM_NATIVE_TIER"] = "0"
            if baseline_tier is None:
                environment["VJ_VM_BASELINE_TIER"] = "0"
            else:
                environment["VJ_VM_BASELINE_TIER"] = "1" if baseline_tier else "0"
            environment.pop("VJ_VM_NATIVE_TIER_TRACE_FILE", None)

        start = time.perf_counter_ns()
        result = subprocess.run(
            [str(binary), "run", str(fixture)],
            cwd=ROOT,
            env=environment,
            text=True,
            capture_output=True,
            check=False,
        )
        elapsed_ms = (time.perf_counter_ns() - start) / 1_000_000
        if result.returncode != 0:
            raise RuntimeError(f"native tier benchmark failed:\n{result.stdout}\n{result.stderr}")
        events = []
        if trace.exists():
            events = [json.loads(line) for line in trace.read_text(encoding="utf-8").splitlines()]
        startup_events = []
        if startup_trace.exists():
            startup_events = [
                json.loads(line) for line in startup_trace.read_text(encoding="utf-8").splitlines()
            ]
        stats = json.loads(stats_file.read_text(encoding="utf-8"))
        return elapsed_ms, result.stdout, events, startup_events, stats


def run_node_once(node: str, mode: str) -> tuple[float, dict[str, object]]:
    start = time.perf_counter_ns()
    result = subprocess.run(
        [node, str(NODE_FIXTURE), mode],
        cwd=ROOT,
        text=True,
        capture_output=True,
        check=False,
    )
    elapsed_ms = (time.perf_counter_ns() - start) / 1_000_000
    if result.returncode != 0:
        raise RuntimeError(f"Node {mode} benchmark failed:\n{result.stdout}\n{result.stderr}")
    lines = [line for line in result.stdout.splitlines() if line.strip()]
    if len(lines) != 1:
        raise RuntimeError(f"Node {mode} benchmark emitted unexpected output: {result.stdout!r}")
    report = json.loads(lines[0])
    if report.get("result") != 73 or report.get("rss_bytes", 0) <= 0:
        raise RuntimeError(f"Node {mode} benchmark returned invalid report: {report!r}")
    report["process_elapsed_ms"] = elapsed_ms
    return elapsed_ms, report


def build_bytecode_artifact(binary: Path, source: Path, output: Path) -> None:
    result = subprocess.run(
        [str(binary), "build", "--emit", "bytecode", str(source), "-o", str(output)],
        cwd=ROOT,
        text=True,
        capture_output=True,
        check=False,
    )
    if result.returncode != 0 or not output.is_file():
        raise RuntimeError(
            f"failed to build bytecode artifact {output}:\n{result.stdout}\n{result.stderr}"
        )


def run_packaged_artifacts(
    binary: Path, iterations: int
) -> tuple[
    dict[str, list[float]],
    dict[str, list[dict[str, object]]],
    dict[str, list[list[dict[str, object]]]],
]:
    samples: dict[str, list[float]] = {"coldStart": [], "hotWorkload": []}
    resource_stats: dict[str, list[dict[str, object]]] = {
        "coldStart": [],
        "hotWorkload": [],
    }
    startup_traces: dict[str, list[list[dict[str, object]]]] = {
        "coldStart": [],
        "hotWorkload": [],
    }
    with tempfile.TemporaryDirectory(prefix="vj-native-tier-artifacts-") as directory:
        temporary = Path(directory)
        cold_artifact = temporary / "cold.vjbc"
        hot_artifact = temporary / "hot.vjbc"
        build_bytecode_artifact(binary, COLD_FIXTURE, cold_artifact)
        build_bytecode_artifact(binary, HOT_FIXTURE, hot_artifact)
        for _ in range(iterations):
            cold_ms, _, _, cold_trace, cold_stats = run_once(
                binary, cold_artifact, False, baseline_tier=True
            )
            hot_ms, _, _, hot_trace, hot_stats = run_once(
                binary, hot_artifact, False, baseline_tier=True
            )
            samples["coldStart"].append(cold_ms)
            samples["hotWorkload"].append(hot_ms)
            resource_stats["coldStart"].append(cold_stats)
            resource_stats["hotWorkload"].append(hot_stats)
            startup_traces["coldStart"].append(cold_trace)
            startup_traces["hotWorkload"].append(hot_trace)
    return samples, resource_stats, startup_traces


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--iterations", type=int, default=3)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    if args.iterations < 1:
        raise SystemExit("--iterations must be positive")
    artifact_root = os.environ.get("VJ_ARTIFACT_ROOT")
    if not artifact_root:
        raise RuntimeError("VJ_ARTIFACT_ROOT is required")
    binary = Path(artifact_root) / "bin/vj"
    node = shutil.which("node")
    if node is None:
        raise RuntimeError("Node.js is required for the cross-runtime benchmark")

    samples: dict[str, dict[str, list[float]]] = {
        "coldStart": {"interpreter": [], "nativeTier": []},
        "hotWorkload": {"interpreter": [], "nativeTier": []},
    }
    promotions: list[dict[str, object]] = []
    startup_traces: dict[str, list[list[dict[str, object]]]] = {
        "interpreter": [],
        "nativeTier": [],
    }
    resource_stats: dict[str, dict[str, list[dict[str, object]]]] = {
        "coldStart": {"interpreter": [], "nativeTier": []},
        "hotWorkload": {"interpreter": [], "nativeTier": []},
    }
    node_samples: dict[str, list[float]] = {"coldStart": [], "hotWorkload": []}
    node_resource_stats: dict[str, list[dict[str, object]]] = {
        "coldStart": [],
        "hotWorkload": [],
    }
    packaged_samples, packaged_resource_stats, packaged_startup_traces = run_packaged_artifacts(
        binary, args.iterations
    )
    for _ in range(args.iterations):
        cold_interpreter_ms, _, _, cold_interpreter_startup, cold_interpreter_stats = run_once(
            binary, COLD_FIXTURE, False
        )
        cold_native_ms, _, _, cold_native_startup, cold_native_stats = run_once(
            binary, COLD_FIXTURE, True
        )
        hot_interpreter_ms, _, _, hot_interpreter_startup, hot_interpreter_stats = run_once(
            binary, HOT_FIXTURE, False
        )
        hot_native_ms, _, native_events, hot_native_startup, hot_native_stats = run_once(
            binary, HOT_FIXTURE, True
        )
        steady_events = [
            event for event in native_events if event.get("event") == "steady_state"
        ]
        if not any(
            event.get("sample_calls") == 100000 and event.get("duration_ms", 0) > 0
            for event in steady_events
        ):
            raise RuntimeError(
                "native tier benchmark did not produce a positive 100000-call steady-state sample"
            )
        samples["coldStart"]["interpreter"].append(cold_interpreter_ms)
        samples["coldStart"]["nativeTier"].append(cold_native_ms)
        samples["hotWorkload"]["interpreter"].append(hot_interpreter_ms)
        samples["hotWorkload"]["nativeTier"].append(hot_native_ms)
        startup_traces["interpreter"].extend(
            [cold_interpreter_startup, hot_interpreter_startup]
        )
        startup_traces["nativeTier"].extend(
            [cold_native_startup, hot_native_startup]
        )
        resource_stats["coldStart"]["interpreter"].append(cold_interpreter_stats)
        resource_stats["coldStart"]["nativeTier"].append(cold_native_stats)
        resource_stats["hotWorkload"]["interpreter"].append(hot_interpreter_stats)
        resource_stats["hotWorkload"]["nativeTier"].append(hot_native_stats)
        cold_node_ms, cold_node_stats = run_node_once(node, "cold")
        hot_node_ms, hot_node_stats = run_node_once(node, "hot")
        node_samples["coldStart"].append(cold_node_ms)
        node_samples["hotWorkload"].append(hot_node_ms)
        node_resource_stats["coldStart"].append(cold_node_stats)
        node_resource_stats["hotWorkload"].append(hot_node_stats)
        promotions.extend(native_events)

    report = {
        "schema": "vj.native-tier-benchmark.v1",
        "fixtures": {
            "coldStart": str(COLD_FIXTURE.relative_to(ROOT)),
            "hotWorkload": str(HOT_FIXTURE.relative_to(ROOT)),
        },
        "iterations": args.iterations,
        "samples_ms": samples,
        "startup_traces": startup_traces,
        "resource_stats": resource_stats,
        "packagedArtifact": {
            "samples_ms": packaged_samples,
            "resource_stats": packaged_resource_stats,
            "startup_traces": packaged_startup_traces,
        },
        "node": {
            "version": subprocess.run(
                [node, "--version"], cwd=ROOT, text=True, capture_output=True, check=True
            ).stdout.strip(),
            "fixture": str(NODE_FIXTURE.relative_to(ROOT)),
            "samples_ms": node_samples,
            "resource_stats": node_resource_stats,
        },
        "promotion_events": promotions,
        "formatter": "independent-not-run",
    }
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(report, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

#!/usr/bin/env python3
"""Measure the unified checked runtime across source and package lanes."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import platform
import shutil
import subprocess
import tempfile
import time
from pathlib import Path
from typing import Any

ROOT = Path(__file__).resolve().parents[2]
HOT_FIXTURE = ROOT / "tests/fixtures/nativeTierPromotionWorkload.vj"
COLD_FIXTURE = ROOT / "tests/fixtures/nativeTierColdWorkload.vj"
NODE_FIXTURE = ROOT / "tests/fixtures/nodeTierWorkload.js"
BASE_PROFILE_FIELDS = (
    "checkedAttempts", "checkedAttemptsByFunction",
    "nativeInstructions", "nativeTraceAttempts",
    "nativeTraceCompletedInstructions", "rootedNativeEntryAttempts",
    "nativeDirectCalls", "nativeDirectFallbacks", "nativeHandoffReasons",
)
LEGACY_CHECKED_FIELDS = ("checkedInstructions",)
CURRENT_CHECKED_FIELDS = (
    "checkedDispatchSteps", "checkedDispatchUnit", "checkedLoopSteps", "checkedLoopUnit",
)
LEGACY_PROFILE_SCHEMAS = {
    f"vj-component-cost/v{version}"
    for version in (9, *range(15, 22))
}
V16_PROFILE_SCHEMAS = {f"vj-component-cost/v{version}" for version in range(16, 22)} | {
    "vj-component-cost/v50"
}
V17_PROFILE_SCHEMAS = {f"vj-component-cost/v{version}" for version in range(17, 22)} | {
    "vj-component-cost/v50"
}
V20_PROFILE_SCHEMAS = {f"vj-component-cost/v{version}" for version in range(20, 22)} | {
    "vj-component-cost/v50"
}
V21_PROFILE_SCHEMAS = {"vj-component-cost/v21", "vj-component-cost/v50"}
V16_PROFILE_FIELDS = (
    "nativeCallFrameTraversalCpuNs", "nativeCallFrameStoragePushCpuNs",
    "nativeCallFrameRecordCpuNs",
)
V17_PROFILE_FIELDS = ("nativeParameterPreflightCpuNs",)
V20_PROFILE_FIELDS = (
    "nativeParameterOwnerSetupCpuNs", "nativeParameterInitializedCheckCpuNs",
    "nativeParameterStagingCpuNs", "nativeParameterPublicationCpuNs",
)
V21_PROFILE_FIELDS = ("nativeParameterBorrowedLeafMapValues",)


def sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def profile_fields(schema: str) -> tuple[str, ...]:
    """Return fields whose meanings are defined by the emitted profile schema."""
    if schema == "vj-component-cost/v50":
        checked_fields = CURRENT_CHECKED_FIELDS
    elif schema in LEGACY_PROFILE_SCHEMAS:
        checked_fields = LEGACY_CHECKED_FIELDS
    else:
        raise RuntimeError(f"unexpected component profile schema: {schema!r}")

    fields = BASE_PROFILE_FIELDS + checked_fields
    if schema in V16_PROFILE_SCHEMAS:
        fields += V16_PROFILE_FIELDS
    if schema in V17_PROFILE_SCHEMAS:
        fields += V17_PROFILE_FIELDS
    if schema in V20_PROFILE_SCHEMAS:
        fields += V20_PROFILE_FIELDS
    if schema in V21_PROFILE_SCHEMAS:
        fields += V21_PROFILE_FIELDS
    return fields


def compact_startup(path: Path) -> dict[str, Any]:
    if not path.is_file():
        raise RuntimeError(f"startup trace missing: {path}")
    records = [json.loads(line) for line in path.read_text(encoding="utf-8").splitlines() if line.strip()]
    if not records or any(record.get("schema") != "vj.startup.v1" for record in records):
        raise RuntimeError(f"invalid startup trace schema: {path}")
    end = next((record for record in records if record.get("phase") == "startup.end"), None)
    if not isinstance(end, dict) or not isinstance(end.get("elapsed_ms"), (int, float)):
        raise RuntimeError(f"startup.end missing or non-numeric: {path}")
    return {
        "schema": "vj.startup.v1",
        "eventCount": len(records),
        "startupEndMs": end["elapsed_ms"],
        "sourceParseMs": next((r.get("duration_ms") for r in records if r.get("phase") == "source.parse"), None),
        "semanticAnalysisMs": next((r.get("duration_ms") for r in records if r.get("phase") == "semantic.analysis"), None),
    }


def run_vj_once(binary: Path, fixture: Path, *, package: bool) -> dict[str, Any]:
    with tempfile.TemporaryDirectory(prefix="vj-unified-tier-bench-") as directory:
        temporary = Path(directory)
        timed_home = temporary / "timed-home"
        timed_tmpdir = temporary / "timed-tmp"
        startup_home = temporary / "startup-home"
        startup_tmpdir = temporary / "startup-tmp"
        for directory in (timed_home, timed_tmpdir, startup_home, startup_tmpdir):
            directory.mkdir()
        input_path = fixture
        if package:
            output = temporary / "workload.vjp"
            build = subprocess.run(
                [str(binary), "build", "--emit", "program", str(fixture), "-o", str(output)],
                cwd=ROOT, text=True, capture_output=True, check=False,
            )
            if build.returncode != 0 or not output.is_file():
                raise RuntimeError(f"checked artifact build failed:\n{build.stdout}\n{build.stderr}")
            input_path = output
        profile_path = temporary / "component-cost.json"
        startup_path = temporary / "startup.jsonl"
        environment = os.environ.copy()
        for variable in tuple(environment):
            if variable.startswith("VJ_VM_") or variable in {"VJ_STARTUP_TRACE_FILE", "VJ_COMPONENT_COST_PROFILE_FILE", "VJ_VM_NATIVE_TIER_TRACE_FILE"}:
                environment.pop(variable, None)
        environment["VJ_COMPONENT_COST_PROFILE_FILE"] = str(profile_path)
        environment["VJ_RUN_CACHE_DIR"] = str(temporary / "timed-run-cache")
        environment["VJ_RUN_USE_ADJACENT_ARTIFACT"] = "0"
        environment["HOME"] = str(timed_home)
        environment["TMPDIR"] = str(timed_tmpdir)
        started = time.perf_counter_ns()
        result = subprocess.run(
            [str(binary), "run", str(input_path)], cwd=ROOT, env=environment,
            text=True, capture_output=True, check=False,
        )
        elapsed_ms = (time.perf_counter_ns() - started) / 1_000_000
        if result.returncode != 73 or result.stdout != "":
            raise RuntimeError(
                f"VJ workload contract failed (status {result.returncode}, stdout={result.stdout!r}):\n{result.stderr}"
            )
        startup_environment = os.environ.copy()
        for variable in tuple(startup_environment):
            if variable.startswith("VJ_VM_") or variable in {"VJ_STARTUP_TRACE_FILE", "VJ_COMPONENT_COST_PROFILE_FILE", "VJ_VM_NATIVE_TIER_TRACE_FILE"}:
                startup_environment.pop(variable, None)
        startup_environment["VJ_STARTUP_TRACE_FILE"] = str(startup_path)
        startup_environment["VJ_RUN_CACHE_DIR"] = str(temporary / "startup-run-cache")
        startup_environment["VJ_RUN_USE_ADJACENT_ARTIFACT"] = "0"
        startup_environment["HOME"] = str(startup_home)
        startup_environment["TMPDIR"] = str(startup_tmpdir)
        startup = subprocess.run(
            [str(binary), "run", str(input_path)], cwd=ROOT, env=startup_environment,
            text=True, capture_output=True, check=False,
        )
        if startup.returncode != 73 or startup.stdout != "":
            raise RuntimeError(
                f"VJ startup trace run failed (status {startup.returncode}, stdout={startup.stdout!r}):\n{startup.stderr}"
            )
        if not profile_path.is_file():
            raise RuntimeError("unified runtime did not emit component cost profile")
        profile = json.loads(profile_path.read_text(encoding="utf-8"))
        schema = profile.get("schema")
        if not isinstance(schema, str):
            raise RuntimeError(f"unexpected component profile schema: {schema!r}")
        execution = profile.get("execution")
        if not isinstance(execution, dict):
            raise RuntimeError("component profile has no execution object")
        selected_fields = profile_fields(schema)
        missing = [field for field in selected_fields if field not in execution]
        if missing:
            raise RuntimeError(f"component profile is missing fields: {missing}")
        mapping_fields = {"checkedAttemptsByFunction", "rootedNativeEntryAttempts", "nativeHandoffReasons"}
        text_fields = {"checkedDispatchUnit", "checkedLoopUnit"}
        for field in selected_fields:
            value = execution[field]
            if field in mapping_fields:
                if not isinstance(value, dict):
                    raise RuntimeError(f"component profile field {field} is not a mapping")
            elif field in text_fields:
                if not isinstance(value, str) or not value:
                    raise RuntimeError(f"component profile field {field} is not a nonempty string")
            elif type(value) not in (int, float):
                raise RuntimeError(f"component profile field {field} is not numeric")
        return {
            "elapsedMs": elapsed_ms,
            "startup": compact_startup(startup_path),
            "profileSchema": schema,
            "execution": {field: execution[field] for field in selected_fields},
            "packageSha256": sha256(input_path) if package else None,
            "cachePolicy": "unique timed and startup cache per sample",
        }


def run_node_once(node: str, mode: str) -> dict[str, Any]:
    with tempfile.TemporaryDirectory(prefix=f"vj-unified-tier-node-{mode}-") as directory:
        temporary = Path(directory)
        home = temporary / "home"
        tmpdir = temporary / "tmp"
        home.mkdir()
        tmpdir.mkdir()
        environment = os.environ.copy()
        environment["HOME"] = str(home)
        environment["TMPDIR"] = str(tmpdir)
        started = time.perf_counter_ns()
        result = subprocess.run(
            [node, str(NODE_FIXTURE), mode], cwd=ROOT, env=environment,
            text=True, capture_output=True, check=False,
        )
        elapsed_ms = (time.perf_counter_ns() - started) / 1_000_000
        if result.returncode != 0:
            raise RuntimeError(f"Node workload failed:\n{result.stdout}\n{result.stderr}")
        lines = [line for line in result.stdout.splitlines() if line.strip()]
        if len(lines) != 1:
            raise RuntimeError(f"Node workload emitted {len(lines)} JSON lines")
        report = json.loads(lines[0])
        required = {"result", "workload_ms", "rss_bytes", "heap_used_bytes"}
        if set(report) != required or report["result"] != 73:
            raise RuntimeError(f"Node workload returned invalid report: {report!r}")
        if any(not isinstance(report[field], (int, float)) or report[field] <= 0 for field in required - {"result"}):
            raise RuntimeError(f"Node workload returned invalid resource values: {report!r}")
        report["processElapsedMs"] = elapsed_ms
        return report


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--iterations", type=int, default=3)
    parser.add_argument("--output", type=Path)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--vj-only", action="store_true", help="run only VJ lanes (the default)")
    mode.add_argument(
        "--with-node", action="store_true",
        help="explicitly run the Node control; omitted by default so VJ-only diagnostics cannot publish a comparison",
    )
    args = parser.parse_args()
    if args.iterations < 1:
        raise SystemExit("--iterations must be positive")
    artifact_root = os.environ.get("VJ_ARTIFACT_ROOT")
    if not artifact_root:
        raise RuntimeError("VJ_ARTIFACT_ROOT is required")
    binary = Path(artifact_root) / "bin/vj"
    node = shutil.which("node") if args.with_node else None
    if args.with_node and node is None:
        raise RuntimeError("Node.js is required when --with-node is explicit")
    lanes: dict[str, list[dict[str, Any]]] = {
        "sourceCold": [], "sourceHot": [], "checkedArtifactCold": [], "checkedArtifactHot": [],
    }
    node_lanes: dict[str, list[dict[str, Any]]] = {"cold": [], "hot": []}
    for _ in range(args.iterations):
        lanes["sourceCold"].append(run_vj_once(binary, COLD_FIXTURE, package=False))
        lanes["sourceHot"].append(run_vj_once(binary, HOT_FIXTURE, package=False))
        lanes["checkedArtifactCold"].append(run_vj_once(binary, COLD_FIXTURE, package=True))
        lanes["checkedArtifactHot"].append(run_vj_once(binary, HOT_FIXTURE, package=True))
        if node is not None:
            node_lanes["cold"].append(run_node_once(node, "cold"))
            node_lanes["hot"].append(run_node_once(node, "hot"))
    git_revision = subprocess.run(
        ["git", "rev-parse", "HEAD"], cwd=ROOT, text=True, capture_output=True, check=True
    ).stdout.strip()
    report: dict[str, Any] = {
        "schema": "vj.unified-tier-benchmark.v3",
        "contract": "single checked runtime owner; no tier selector overrides",
        "identity": {
            "gitRevision": git_revision,
            "producerSha256": sha256(binary),
            "nodeVersion": (subprocess.run([node, "--version"], cwd=ROOT, text=True, capture_output=True, check=True).stdout.strip()
                            if node is not None else None),
            "platform": platform.platform(),
            "machine": platform.machine(),
            "buildConfiguration": binary.parent.parent.name,
            "benchmarkHarnessSha256": sha256(Path(__file__).resolve()),
            "fixtures": {
                "vjCold": {"path": str(COLD_FIXTURE.relative_to(ROOT)), "sha256": sha256(COLD_FIXTURE)},
                "vjHot": {"path": str(HOT_FIXTURE.relative_to(ROOT)), "sha256": sha256(HOT_FIXTURE)},
                **({"node": {"path": str(NODE_FIXTURE.relative_to(ROOT)), "sha256": sha256(NODE_FIXTURE)}}
                   if node is not None else {}),
            },
            "commands": {
                "vjSource": [str(binary), "run", "<fixture.vj>"],
                "vjArtifactBuild": [str(binary), "build", "--emit", "program", "<fixture.vj>", "-o", "<workload.vjp>"],
                "vjArtifactRun": [str(binary), "run", "<workload.vjp>"],
                **({"node": [node, str(NODE_FIXTURE), "<cold|hot>"]} if node is not None else {}),
            },
        },
        "iterations": args.iterations,
        "lanes": lanes,
        "nodeComparison": "run-explicitly" if node is not None else "not run",
        "node": node_lanes if node is not None else "not run",
    }
    rendered = json.dumps(report, indent=2) + "\n"
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(rendered, encoding="utf-8")
    print(rendered, end="")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

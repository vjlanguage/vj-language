#!/usr/bin/env python3
"""Verify that ordinary ``vj run`` reuses a valid cache by default."""

from __future__ import annotations

import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import time


REQUIRED_FILES = (
    "testModuleDiamondImport.vj",
    "diamondEntry.vj",
    "diamondLeaf.vj",
    "diamondLeft.vj",
    "diamondRight.vj",
)

FORBIDDEN_WARM_OUTPUT = (
    "Phase 1: Parsing source file...",
    "Phase 2: Semantic analysis...",
    "Phase 2c: Materializing entry from installed module pack...",
    "Phase 2c: Refreshing cached module graph...",
    "Phase 3: Generating IR...",
    "Phase 4: Generating bytecode...",
    "Rebuilt module cache",
    "Compiler dependency level",
    "Compiler workers:",
    "Module graph ready",
)

FORBIDDEN_WARM_PHASES = {
    "source.parse",
    "semantic.analysis",
    "ir.generate",
    "bytecode.generate",
    "module.pack.materialize",
    "module.cache.refresh",
    "module.aggregate.relink",
    "bytecode.relink",
}


def run(command: list[str], environment: dict[str, str], cwd: Path) -> subprocess.CompletedProcess[str]:
    return subprocess.run(command, cwd=cwd, env=environment, capture_output=True, text=True)


def copy_fixture_tree(source: Path, destination: Path) -> None:
    destination.mkdir()
    for name in REQUIRED_FILES:
        shutil.copy2(source / name, destination / name)


def trace_events(path: Path) -> list[dict[str, object]]:
    if not path.is_file():
        raise RuntimeError(f"startup trace was not written: {path}")
    return [json.loads(line) for line in path.read_text(encoding="utf-8").splitlines() if line]


def trace_phases(path: Path) -> list[str]:
    return [event["phase"] for event in trace_events(path)]


def require_positive_timing(output: str, label: str, prefix: str) -> None:
    match = re.search(rf"{re.escape(prefix)}([0-9]+(?:\.[0-9]+)?)ms", output)
    if match is None or float(match.group(1)) <= 0:
        raise RuntimeError(f"{label} did not expose a positive timing for {prefix}")


def wait_for_manifest(cache: Path, timeout_seconds: float = 30.0) -> Path:
    """Wait for the detached cold-run prewarm to publish its manifest."""
    deadline = time.monotonic() + timeout_seconds
    while time.monotonic() < deadline:
        manifests = sorted(cache.glob("*/entry.manifest"))
        if len(manifests) == 1:
            manifest = manifests[0]
            linked_record = next(
                (
                    line.removeprefix("linked\t")
                    for line in manifest.read_text(encoding="utf-8").splitlines()
                    if line.startswith("linked\t")
                ),
                "",
            )
            # Publication is intentionally asynchronous. The manifest can
            # become visible a few scheduling ticks before the linked image;
            # admit the warm run only after both halves of the contract exist.
            if linked_record and Path(linked_record).is_file():
                return manifest
        time.sleep(0.05)
    manifests = sorted(cache.glob("*/entry.manifest"))
    if len(manifests) != 1:
        prewarm_logs = sorted(cache.glob("*/module-prewarm.log"))
        details = ""
        if prewarm_logs:
            details = f"; latest prewarm log:\n{prewarm_logs[-1].read_text(encoding='utf-8')}"
        raise RuntimeError(
            f"expected one default run-cache manifest, found {len(manifests)}{details}"
        )
    return manifests[0]


def require_success(result: subprocess.CompletedProcess[str], label: str) -> str:
    output = result.stdout + result.stderr
    if result.returncode != 0:
        raise RuntimeError(f"{label} failed (rc={result.returncode}):\n{output}")
    return output


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    artifact_root = os.environ.get("VJ_ARTIFACT_ROOT", "")
    binary = Path(artifact_root) / "bin/vj"
    if not binary.is_file():
        raise SystemExit("VJ_ARTIFACT_ROOT/bin/vj is required")

    with tempfile.TemporaryDirectory(prefix="stage12_2_default_cache_") as directory:
        root = Path(directory)
        fixture = root / "fixture"
        copy_fixture_tree(repo_root / "tests/module/workstream2", fixture)
        entry = fixture / "testModuleDiamondImport.vj"
        cache = root / "run-cache"
        clean_cwd = root / "clean-cwd"
        clean_cwd.mkdir()

        default_environment = dict(os.environ)
        default_environment.pop("VJ_RUN_CACHE", None)
        default_environment["VJ_RUN_CACHE_DIR"] = str(cache)
        default_environment["VJ_STDLIB_SEMANTIC_PACK"] = str(root / "missing-semantic-pack.vjsi")
        default_environment["VJ_STDLIB_MODULE_PACK_DIR"] = str(root / "missing-module-pack")
        # Exercise the module/entry cache while keeping the adjacent-image
        # selector out of this test. These are separate startup lanes.
        default_environment["VJ_RUN_USE_ADJACENT_ARTIFACT"] = "0"
        # Keep automatic startup-image publication out of this cache-class
        # checker; otherwise the product correctly skips the duplicate module
        # producer while this test incorrectly waits for entry.manifest.
        default_environment["VJ_RUN_AUTO_IMAGE"] = "0"

        cold_trace = root / "cold.jsonl"
        cold_environment = dict(default_environment)
        cold_environment["VJ_STARTUP_TRACE_FILE"] = str(cold_trace)
        cold = run([str(binary), "run", str(entry)], cold_environment, clean_cwd)
        cold_output = require_success(cold, "cold default-cache run")
        if "Phase 1: Parsing source file..." not in cold_output or "Run Succeeded" not in cold_output:
            raise RuntimeError("cold default-cache run did not expose source compilation")
        require_positive_timing(cold_output, "cold default-cache run", "Parse complete (")
        require_positive_timing(cold_output, "cold default-cache run", "Semantic analysis complete (")
        require_positive_timing(cold_output, "cold default-cache run", "Total runtime: ")
        cold_events = trace_events(cold_trace)
        cold_phases = {event["phase"] for event in cold_events}
        if not {"source.parse", "semantic.analysis", "vm.execute.begin", "vm.execute.end"} <= cold_phases:
            raise RuntimeError(f"cold default-cache trace did not expose compile and VM phases: {sorted(cold_phases)}")
        for event in cold_events:
            if not isinstance(event.get("duration_ms"), (int, float)):
                raise RuntimeError("cold default-cache trace contains a non-numeric duration")

        manifest = wait_for_manifest(cache)
        if list(cache.glob("*/entry.manifest.tmp")):
            raise RuntimeError("cache publication left a temporary entry manifest behind")

        warm_trace = root / "warm.jsonl"
        warm_environment = dict(default_environment)
        warm_environment["VJ_STARTUP_TRACE_FILE"] = str(warm_trace)
        warm = run([str(binary), "run", str(entry)], warm_environment, clean_cwd)
        warm_output = require_success(warm, "warm default-cache run")
        if list(cache.glob("*/entry.manifest.tmp")):
            raise RuntimeError("warm cache admission observed a temporary entry manifest")
        warm_cache_hit_markers = (
            "Phase 1: Reusing cached bytecode...",
            "Run cache artifact:",
            "Linked image:",
            "Prepared artifact:",
        )
        if (
            not any(marker in warm_output for marker in warm_cache_hit_markers)
            or (
                "Cache hit (" not in warm_output
                and "Run cache artifact:" not in warm_output
                and "Linked image:" not in warm_output
                and "Prepared artifact:" not in warm_output
            )
        ):
            raise RuntimeError("warm default-cache run did not take the default cache-hit path")
        for forbidden in FORBIDDEN_WARM_OUTPUT:
            if forbidden in warm_output:
                raise RuntimeError(f"warm default-cache run re-entered compilation: {forbidden}")
        warm_phases = trace_phases(warm_trace)
        warm_load_phases = {
            "cache.load",
            "run-cache.load",
            "startup.image.prepared.mmap",
            "artifact.load",
        }
        if (
            not warm_load_phases.intersection(warm_phases)
            or not {"vm.execute.begin", "vm.execute.end"} <= set(warm_phases)
        ):
            raise RuntimeError(
                "warm default-cache trace did not show cache load and VM execution: "
                f"{warm_phases}"
            )
        unexpected = FORBIDDEN_WARM_PHASES.intersection(warm_phases)
        if unexpected:
            raise RuntimeError(f"warm default-cache trace re-entered compilation: {sorted(unexpected)}")

        manifest_text = manifest.read_text(encoding="utf-8").splitlines()
        linked_record = next(
            (line.removeprefix("linked\t") for line in manifest_text if line.startswith("linked\t")),
            "",
        )
        linked_artifact = Path(linked_record)
        if not linked_artifact.is_file():
            raise RuntimeError(f"warm cache manifest did not point to a linked artifact: {linked_record}")
        original_linked_artifact = linked_artifact.read_bytes()
        linked_artifact.write_bytes(b"corrupt linked artifact")
        try:
            corrupt_environment = dict(default_environment)
            corrupt_environment["VJ_STARTUP_TRACE_FILE"] = str(root / "corrupt.jsonl")
            corrupt = run([str(binary), "run", str(entry)], corrupt_environment, clean_cwd)
            corrupt_output = require_success(corrupt, "corrupt linked artifact split-graph recovery")
            # The linked image is an optional promotion of the independent
            # split module graph.  Corrupting that promotion must not force a
            # source frontend restart when the authenticated split graph is
            # still complete; the pre-frontend cache boundary should recover
            # directly from that graph.
            if "Run Succeeded" not in corrupt_output or "Run cache artifact:" not in corrupt_output:
                raise RuntimeError(
                    "corrupt linked artifact did not recover from the split graph"
                )
            if "Phase 1: Parsing source file..." in corrupt_output:
                raise RuntimeError("corrupt linked artifact forced an avoidable source frontend")
        finally:
            linked_artifact.write_bytes(original_linked_artifact)

        disabled_environment = dict(default_environment)
        disabled_environment["VJ_RUN_CACHE"] = "0"
        disabled_environment["VJ_RUN_USE_ADJACENT_ARTIFACT"] = "0"
        disabled_trace = root / "disabled.jsonl"
        disabled_environment["VJ_STARTUP_TRACE_FILE"] = str(disabled_trace)
        disabled = run([str(binary), "run", str(entry)], disabled_environment, clean_cwd)
        disabled_output = require_success(disabled, "explicit cache-disabled run")
        if "Phase 1: Parsing source file..." not in disabled_output or "Run Succeeded" not in disabled_output:
            raise RuntimeError("explicit cache-disabled run did not provide the negative control")
        if "Reusing cached bytecode" in disabled_output or "Cache hit (" in disabled_output:
            raise RuntimeError("explicit cache-disabled run reused the default cache")

        native = root / "native"
        native_build = run(
            [str(binary), "build", str(entry), "--emit", "exe", "--no-cache", "-o", str(native)],
            default_environment,
            clean_cwd,
        )
        require_success(native_build, "native parity build")
        native_run = run([str(native)], default_environment, clean_cwd)
        require_success(native_run, "native parity run")

    print(
        "verified default vj run cache reuse: cold source compile, warm cache hit "
        "without compiler phases, explicit cache-disabled negative control, VM/native parity"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

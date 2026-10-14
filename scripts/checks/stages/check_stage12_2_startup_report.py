#!/usr/bin/env python3
"""Produce the five-row P1-04 source-run startup report."""

from __future__ import annotations

import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import time


DIAMOND_FILES = (
    "testModuleDiamondImport.vj",
    "diamondEntry.vj",
    "diamondLeaf.vj",
    "diamondLeft.vj",
    "diamondRight.vj",
)

API_FILES = (
    "testModuleApiDirtyClosureIncremental.vj",
    "apiDirtyEntry.vj",
    "apiDirtyLeaf.vj",
    "apiDirtyLeft.vj",
    "apiDirtyRight.vj",
    "apiStableEntry.vj",
    "apiStableLeaf.vj",
)

STATS = re.compile(
    r"Incremental run stats \(changed_modules=(.*), dirty_closure_size=(\d+), "
    r"rebuilt_modules=(\d+), reused_modules=(\d+), relink_result=([^)]+)\)"
)

API_CHANGED_LEAF_SOURCE = """export func sharedValue() -> int {
    return 10;
}

export func sharedProbe(offset: int) -> int {
    return 11 + offset;
}
"""


def copy_files(source: Path, destination: Path, names: tuple[str, ...]) -> None:
    destination.mkdir()
    for name in names:
        shutil.copy2(source / name, destination / name)


def environment(
    cache: Path, root: Path, trace: Path | None = None, debug_cache: bool = False
) -> dict[str, str]:
    result = dict(os.environ)
    result.pop("VJ_RUN_CACHE", None)
    result["VJ_RUN_CACHE_DIR"] = str(cache)
    # Keep the report on the local module-cache lane. Installed packs are a
    # separate startup-image lane and would hide the dirty-closure counters.
    result["VJ_STDLIB_SEMANTIC_PACK"] = str(root / "missing-semantic-pack.vjsi")
    result["VJ_STDLIB_MODULE_PACK_DIR"] = str(root / "missing-module-pack")
    # This report owns the split module-cache/incremental lane. Keep the
    # separate adjacent linked-image lane disabled so a detached publisher
    # cannot satisfy the warm row before the dirty-closure assertions run.
    result["VJ_RUN_USE_ADJACENT_ARTIFACT"] = "0"
    if debug_cache:
        result["VJ_RUN_CACHE_DEBUG"] = "1"
    if trace is not None:
        result["VJ_STARTUP_TRACE_FILE"] = str(trace)
    return result


def run_vj(
    binary: Path,
    entry: Path,
    cache: Path,
    root: Path,
    trace: Path | None = None,
    debug_cache: bool = False,
) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        [str(binary), "run", str(entry)],
        cwd=root,
        env=environment(cache, root, trace, debug_cache),
        capture_output=True,
        text=True,
    )


def require_success(result: subprocess.CompletedProcess[str], label: str) -> str:
    output = result.stdout + result.stderr
    if result.returncode != 0 or "Run Succeeded" not in output:
        raise RuntimeError(f"{label} failed (rc={result.returncode}):\n{output}")
    return output


def parse_stats(output: str) -> tuple[str, int, int, int, str]:
    match = STATS.search(output)
    if not match:
        raise RuntimeError(f"missing incremental startup stats:\n{output}")
    return (
        match.group(1),
        int(match.group(2)),
        int(match.group(3)),
        int(match.group(4)),
        match.group(5),
    )


def trace_phases(path: Path) -> set[str]:
    records = [json.loads(line) for line in path.read_text(encoding="utf-8").splitlines() if line]
    if any(record.get("schema") != "vj.startup.v1" for record in records):
        raise RuntimeError(f"startup trace has an invalid schema: {path}")
    if any(not isinstance(record.get("duration_ms"), (int, float)) for record in records):
        raise RuntimeError(f"startup trace has a non-numeric duration: {path}")
    return {record["phase"] for record in records}


def require_manifest(cache: Path) -> Path:
    deadline = time.monotonic() + 30.0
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
            # The cold run publishes the manifest and linked image from a
            # detached producer. Do not start the warm row between those two
            # publication steps.
            prewarm_lock = manifest.parent / ".prewarm.lock"
            linked_path = Path(linked_record) if linked_record else None
            linked_complete = (
                linked_path is not None
                and Path(str(linked_path) + ".complete").is_file()
            )
            if linked_record and linked_path.is_file() and linked_complete and not prewarm_lock.exists():
                return manifest
        time.sleep(0.05)
    manifests = sorted(cache.glob("*/entry.manifest"))
    raise RuntimeError(f"expected one complete entry manifest below {cache}, found {len(manifests)}")


def require_native_parity(binary: Path, entry: Path, cache: Path, root: Path, output: Path) -> None:
    build = subprocess.run(
        [str(binary), "build", str(entry), "--emit", "exe", "--no-cache", "-o", str(output)],
        cwd=root,
        env=environment(cache, root),
        capture_output=True,
        text=True,
    )
    if build.returncode != 0 or not output.is_file():
        raise RuntimeError(f"native parity build failed:\n{build.stdout}\n{build.stderr}")
    run = subprocess.run([str(output)], cwd=root, capture_output=True, text=True)
    if run.returncode != 0:
        raise RuntimeError(f"native parity run failed:\n{run.stdout}\n{run.stderr}")


def main() -> int:
    artifact_root = os.environ.get("VJ_ARTIFACT_ROOT", "")
    binary = Path(artifact_root) / "bin/vj"
    if not binary.is_file():
        raise SystemExit("VJ_ARTIFACT_ROOT/bin/vj is required")
    fixture_source = Path(__file__).resolve().parents[3] / "tests/module/workstream2"
    rows: list[dict[str, object]] = []

    with tempfile.TemporaryDirectory(prefix="stage12_2_startup_report_") as directory:
        root = Path(directory)
        fixture = root / "diamond"
        copy_files(fixture_source, fixture, DIAMOND_FILES)
        entry = fixture / "testModuleDiamondImport.vj"
        cache = root / "diamond-cache"

        cold_trace = root / "cold.jsonl"
        cold = require_success(run_vj(binary, entry, cache, root, cold_trace), "cold source")
        if "Phase 1: Parsing source file..." not in cold:
            raise RuntimeError("cold source row did not expose source compilation")
        require_manifest(cache)
        cold_phases = trace_phases(cold_trace)
        if not {"source.parse", "semantic.analysis", "vm.execute.begin", "vm.execute.end"} <= cold_phases:
            raise RuntimeError(f"cold source row lacks compile/VM phases: {sorted(cold_phases)}")
        rows.append({"scenario": "cold-source", "status": "pass", "phases": sorted(cold_phases)})

        warm_trace = root / "warm.jsonl"
        warm = require_success(run_vj(binary, entry, cache, root, warm_trace), "warm source")
        if "Cache hit (" not in warm:
            raise RuntimeError(
                "warm source row did not hit the valid entry cache:\n" + warm
            )
        warm_phases = trace_phases(warm_trace)
        forbidden = {
            "source.parse",
            "semantic.analysis",
            "ir.generate",
            "bytecode.generate",
            "module.cache.refresh",
            "bytecode.relink",
        }
        if warm_phases & forbidden:
            raise RuntimeError(f"warm source row re-entered compiler phases: {sorted(warm_phases & forbidden)}")
        rows.append({"scenario": "warm-source", "status": "pass", "phases": sorted(warm_phases)})

        leaf = fixture / "diamondLeaf.vj"
        leaf.write_text(
            leaf.read_text(encoding="utf-8").replace(
                "export func sharedValue() -> int {\n    return 10;\n}",
                "export func sharedValue() -> int {\n    let base = 9;\n    return base + 1;\n}",
            ),
            encoding="utf-8",
        )
        leaf_run = require_success(run_vj(binary, entry, cache, root), "leaf edit")
        changed, dirty, rebuilt, reused, relink = parse_stats(leaf_run)
        if changed != str(leaf.resolve()) or (dirty, rebuilt, reused, relink) != (1, 1, 4, "rewritten"):
            raise RuntimeError(
                "leaf row has the wrong closure: "
                f"changed={changed} dirty={dirty} rebuilt={rebuilt} reused={reused} relink={relink}"
            )
        if "Phase 3: Generating" in leaf_run or "Phase 4: Generating" in leaf_run:
            raise RuntimeError("leaf row fell back to whole-entry code generation")
        rows.append(
            {
                "scenario": "leaf-edit",
                "status": "pass",
                "dirty_closure_size": dirty,
                "rebuilt_modules": rebuilt,
                "reused_modules": reused,
                "relink_result": relink,
            }
        )
        require_native_parity(binary, entry, cache, root, root / "leaf-native")

        api_fixture = root / "api"
        copy_files(fixture_source, api_fixture, API_FILES)
        api_entry = api_fixture / "testModuleApiDirtyClosureIncremental.vj"
        api_cache = root / "api-cache"
        require_success(run_vj(binary, api_entry, api_cache, root), "API setup")
        require_manifest(api_cache)
        (api_fixture / "apiDirtyLeaf.vj").write_text(API_CHANGED_LEAF_SOURCE, encoding="utf-8")
        api_run = require_success(run_vj(binary, api_entry, api_cache, root), "public-interface edit")
        api_changed, api_dirty, api_rebuilt, api_reused, api_relink = parse_stats(api_run)
        if api_changed != str((api_fixture / "apiDirtyLeaf.vj").resolve()) or (
            api_dirty,
            api_rebuilt,
            api_reused,
            api_relink,
        ) != (5, 5, 2, "rewritten"):
            raise RuntimeError(
                "public-interface row has the wrong closure: "
                f"changed={api_changed} dirty={api_dirty} rebuilt={api_rebuilt} "
                f"reused={api_reused} relink={api_relink}"
            )
        rows.append(
            {
                "scenario": "public-interface-edit",
                "status": "pass",
                "dirty_closure_size": api_dirty,
                "rebuilt_modules": api_rebuilt,
                "reused_modules": api_reused,
                "relink_result": api_relink,
            }
        )

        invalid_fixture = root / "invalid"
        copy_files(fixture_source, invalid_fixture, DIAMOND_FILES)
        invalid_entry = invalid_fixture / "testModuleDiamondImport.vj"
        invalid_cache = root / "invalid-cache"
        require_success(run_vj(binary, invalid_entry, invalid_cache, root), "invalid-cache setup")
        invalid_manifest = require_manifest(invalid_cache)
        linked = invalid_manifest.parent / "linked" / "entry.vjbc"
        if not linked.is_file():
            raise RuntimeError(f"invalid-cache setup has no linked artifact: {linked}")
        corrupted = bytearray(linked.read_bytes())
        corrupted[-1] ^= 0x01
        linked.write_bytes(corrupted)
        complete = Path(str(linked) + ".complete")
        if complete.is_file():
            complete_corrupted = bytearray(complete.read_bytes())
            complete_corrupted[-1] ^= 0x01
            complete.write_bytes(complete_corrupted)
        invalid_trace = root / "invalid.jsonl"
        invalid = require_success(
            run_vj(binary, invalid_entry, invalid_cache, root, invalid_trace, debug_cache=True),
            "invalid cache recovery",
        )
        if "✓ Cache hit (" in invalid:
            raise RuntimeError("invalid cache row reused a corrupt linked artifact")
        if "Unreadable cached entry image" not in invalid and "linked artifact unreadable" not in invalid:
            raise RuntimeError("invalid cache row did not report owning cache rejection")
        invalid_phases = trace_phases(invalid_trace)
        if "source.parse" not in invalid_phases or "cache.load" in invalid_phases:
            raise RuntimeError(f"invalid cache row did not recover through source compilation: {invalid_phases}")
        rows.append({"scenario": "invalid-cache", "status": "pass", "phases": sorted(invalid_phases)})

    expected = [
        "cold-source",
        "warm-source",
        "leaf-edit",
        "public-interface-edit",
        "invalid-cache",
    ]
    if [row["scenario"] for row in rows] != expected:
        raise RuntimeError(f"startup report rows are incomplete: {rows}")
    for row in rows:
        print(json.dumps(row, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

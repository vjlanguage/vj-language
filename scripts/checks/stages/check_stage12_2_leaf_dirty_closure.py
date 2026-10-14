#!/usr/bin/env python3

import os
import json
import re
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path


REQUIRED_FILES = [
    "testModuleDiamondImport.vj",
    "diamondEntry.vj",
    "diamondLeaf.vj",
    "diamondLeft.vj",
    "diamondRight.vj",
]


def copy_fixture_tree(src_dir: Path, dst_dir: Path) -> None:
    dst_dir.mkdir(parents=True, exist_ok=True)
    for name in REQUIRED_FILES:
        shutil.copy2(src_dir / name, dst_dir / name)


def canonical_path(path: Path) -> str:
    return os.path.realpath(str(path))


def source_fingerprint(path: Path) -> str:
    value = 14695981039346656037
    for byte in path.read_bytes():
        value ^= byte
        value = (value * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return f"{value:016x}"


def run_vj(
    binary: Path,
    entry_path: Path,
    cache_dir: Path,
    prepare: bool = False,
    reason_path: Path | None = None,
) -> subprocess.CompletedProcess[str]:
    env = os.environ.copy()
    env["VJ_RUN_CACHE_DIR"] = str(cache_dir)
    # The product run keeps prewarm detached; this focused audit may request
    # the producer completion boundary before inspecting its manifest.
    env["VJ_RUN_PREWARM_WAIT_FOR_READY"] = "1"
    if reason_path is not None:
        env["VJ_RUN_CACHE_REASON_FILE"] = str(reason_path)
    return subprocess.run(
        [str(binary), "run", "--prepare-module-cache", str(entry_path)] if prepare
        else [str(binary), "run", str(entry_path)],
        check=True,
        capture_output=True,
        text=True,
        env=env,
    )


def find_single_entry_manifest(cache_dir: Path, timeout_seconds: float = 10.0) -> Path:
    # The source run deliberately detaches module-cache publication so cache
    # generation never lengthens listener startup. Synchronize the audit at the
    # artifact boundary instead of treating the producer's normal short tail
    # as a missing cache.
    deadline = time.monotonic() + timeout_seconds
    while True:
        manifests = sorted(cache_dir.glob("*/entry.manifest"))
        if len(manifests) == 1:
            return manifests[0]
        if time.monotonic() >= deadline:
            raise RuntimeError(
                f"expected exactly one entry.manifest below {cache_dir}, found {len(manifests)}"
            )
        time.sleep(0.05)


def parse_module_manifest(manifest_path: Path) -> dict[str, str]:
    parsed: dict[str, str] = {}
    for raw_line in manifest_path.read_text(encoding="utf-8").splitlines():
        parts = raw_line.split("\t", 1)
        if len(parts) == 2:
            parsed[parts[0]] = parts[1]
    return parsed


def find_module_artifact(entry_manifest: Path, canonical_module_path: str) -> Path:
    for raw_line in entry_manifest.read_text(encoding="utf-8").splitlines():
        parts = raw_line.split("\t")
        if len(parts) == 5 and parts[0] == "module" and os.path.realpath(parts[2]) == canonical_module_path:
            return Path(parts[4])
    raise RuntimeError(
        f"entry manifest does not record canonical module path {canonical_module_path}"
    )


def find_module_manifest(entry_manifest: Path, canonical_module_path: str) -> Path:
    for raw_line in entry_manifest.read_text(encoding="utf-8").splitlines():
        parts = raw_line.split("\t")
        if len(parts) == 5 and parts[0] == "module" and os.path.realpath(parts[2]) == canonical_module_path:
            return Path(parts[3])
    raise RuntimeError(
        f"entry manifest does not record module manifest for {canonical_module_path}"
    )


def find_module_source_fingerprint(entry_manifest: Path, canonical_module_path: str) -> str:
    module_manifest = find_module_manifest(entry_manifest, canonical_module_path)
    parsed = parse_module_manifest(module_manifest)
    source_fingerprint = parsed.get("sfp")
    if not source_fingerprint:
        raise RuntimeError(f"module manifest has no source fingerprint: {module_manifest}")
    return source_fingerprint


def find_linked_artifact(entry_manifest: Path) -> Path:
    for raw_line in entry_manifest.read_text(encoding="utf-8").splitlines():
        parts = raw_line.split("\t", 1)
        if len(parts) == 2 and parts[0] == "linked":
            return Path(parts[1])
    raise RuntimeError(f"entry manifest has no linked artifact: {entry_manifest}")


def parse_cache_stats(stdout: str) -> tuple[int, int]:
    incremental = re.search(
        r"Incremental run stats \(changed_modules=.*?, dirty_closure_size=\d+, "
        r"rebuilt_modules=(\d+), reused_modules=(\d+),[^)]*\)",
        stdout,
    )
    if incremental:
        return int(incremental.group(2)), int(incremental.group(1))
    cache = re.search(
        r"(?:Module bytecode cache ready|Split images ready) \(.*?"
        r"reused=(\d+), rebuilt=(\d+),",
        stdout,
    )
    if cache:
        return int(cache.group(1)), int(cache.group(2))
    cache = re.search(
        r"(?:Module bytecode cache ready|Split images ready) \(.*?"
        r"rebuilt=(\d+), reused=(\d+),",
        stdout,
    )
    if cache:
        return int(cache.group(2)), int(cache.group(1))
    raise RuntimeError(
        "run output did not report per-module bytecode cache statistics:\n" + stdout
    )


def parse_phase_timings(stdout: str) -> dict[str, float]:
    semantic = re.search(r"Semantic analysis complete \(([0-9.]+)ms\)", stdout)
    cache = re.search(
        r"Module bytecode cache ready \(.*?([0-9.]+)ms; planning=([0-9.]+)ms, "
        r"compile=([0-9.]+)ms, queue=([0-9.]+)ms, worker=([0-9.]+)ms, "
        r"ir=([0-9.]+)ms, bytecode=([0-9.]+)ms, publish=([0-9.]+)ms",
        stdout,
    )
    if not semantic or not cache:
        raise RuntimeError("run output did not report semantic and module-cache timings:\n" + stdout)
    return {
        "semantic": float(semantic.group(1)),
        "cache_total": float(cache.group(1)),
        "planning": float(cache.group(2)),
        "compile": float(cache.group(3)),
        "queue": float(cache.group(4)),
        "worker": float(cache.group(5)),
        "ir": float(cache.group(6)),
        "bytecode": float(cache.group(7)),
        "publish": float(cache.group(8)),
    }


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    binary = Path(os.environ["VJ_ARTIFACT_ROOT"]) / "bin/vj"
    fixture_dir = repo_root / "tests/module/workstream2"

    if not binary.exists():
        print(f"missing binary: {binary}", file=sys.stderr)
        return 1

    with tempfile.TemporaryDirectory(prefix="stage12_2_leaf_dirty_") as tmpdir:
        tmp_root = Path(tmpdir)
        fixture_copy = tmp_root / "fixture"
        cache_dir = tmp_root / "cache"
        reason_path = tmp_root / "cache-reasons.jsonl"
        copy_fixture_tree(fixture_dir, fixture_copy)
        environment = os.environ.copy()
        environment["VJ_RUN_CACHE_DIR"] = str(cache_dir)

        entry_path = fixture_copy / "testModuleDiamondImport.vj"
        entry_module_path = fixture_copy / "testModuleDiamondImport.vj"
        diamond_entry_path = fixture_copy / "diamondEntry.vj"
        leaf_path = fixture_copy / "diamondLeaf.vj"
        left_path = fixture_copy / "diamondLeft.vj"
        right_path = fixture_copy / "diamondRight.vj"

        first = run_vj(binary, entry_path, cache_dir, prepare=True, reason_path=reason_path)
        entry_manifest = find_single_entry_manifest(cache_dir)
        # This checker owns per-module bytecode invalidation.  The linked entry
        # artifact belongs to the separate entry-link/startup-image contract
        # and is intentionally not required by --prepare-module-cache.

        artifact_paths = {
            "entry": find_module_artifact(entry_manifest, canonical_path(entry_module_path)),
            "diamondEntry": find_module_artifact(entry_manifest, canonical_path(diamond_entry_path)),
            "diamondLeaf": find_module_artifact(entry_manifest, canonical_path(leaf_path)),
            "diamondLeft": find_module_artifact(entry_manifest, canonical_path(left_path)),
            "diamondRight": find_module_artifact(entry_manifest, canonical_path(right_path)),
        }
        for name, artifact in artifact_paths.items():
            if not artifact.is_file():
                raise RuntimeError(f"expected cached module bytecode artifact for {name}: {artifact}")


        original_source = leaf_path.read_text(encoding="utf-8")
        leaf_path.write_text(
            original_source.replace(
                "export func sharedValue() -> int {\n    return 10;\n}\n",
                "export func sharedValue() -> int {\n    let base = 9;\n    return base + 1;\n}\n",
            ),
            encoding="utf-8",
        )

        second = run_vj(binary, entry_path, cache_dir, prepare=True, reason_path=reason_path)
        reused_count, rebuilt_count = parse_cache_stats(second.stdout)
        timings = parse_phase_timings(second.stdout)
        if timings["compile"] <= 0 or timings["worker"] <= 0 or timings["ir"] <= 0:
            raise RuntimeError(f"rebuilt leaf did not produce code-generation timing evidence: {timings}")
        if reused_count < 4 or rebuilt_count != 1:
            raise RuntimeError(
                "expected one rebuilt leaf module and at least four reused clean local modules, "
                f"got reused={reused_count} rebuilt={rebuilt_count}"
            )

        reasons = [json.loads(line) for line in reason_path.read_text(encoding="utf-8").splitlines()]
        reason_by_module = {os.path.realpath(row["module"]): row for row in reasons}
        expected_paths = {
            canonical_path(entry_module_path),
            canonical_path(diamond_entry_path),
            canonical_path(leaf_path),
            canonical_path(left_path),
            canonical_path(right_path),
        }
        if set(reason_by_module) != expected_paths:
            raise RuntimeError(
                "module cache reason file does not cover the complete fixture graph: "
                f"expected={sorted(expected_paths)} observed={sorted(reason_by_module)}"
            )
        leaf_reason = reason_by_module[canonical_path(leaf_path)]
        if leaf_reason["action"] != "rebuild" or leaf_reason["reason"] != "source-changed":
            raise RuntimeError(f"leaf cache decision was not source-changed rebuild: {leaf_reason}")
        for clean_path in expected_paths - {canonical_path(leaf_path)}:
            clean_reason = reason_by_module[clean_path]
            if clean_reason["action"] != "reuse" or clean_reason["reason"] != "valid-artifact":
                raise RuntimeError(f"clean module cache decision was not reuse: {clean_reason}")

        second_entry_manifest = find_single_entry_manifest(cache_dir)

        second_artifact_paths = {
            name: find_module_artifact(second_entry_manifest, canonical_path(path))
            for name, path in {
                "entry": entry_module_path,
                "diamondEntry": diamond_entry_path,
                "diamondLeaf": leaf_path,
                "diamondLeft": left_path,
                "diamondRight": right_path,
            }.items()
        }

        if leaf_path.read_text(encoding="utf-8") == original_source:
            raise RuntimeError("leaf fixture edit was not applied")

        leaf_manifest = find_module_manifest(second_entry_manifest, canonical_path(leaf_path))
        leaf_manifest_text = leaf_manifest.read_text(encoding="utf-8")
        if not leaf_manifest_text:
            raise RuntimeError(f"rebuilt leaf module manifest is empty: {leaf_manifest}")
        manifest_source_fingerprint = parse_module_manifest(leaf_manifest).get("sfp", "")
        if manifest_source_fingerprint != source_fingerprint(leaf_path):
            raise RuntimeError(
                "rebuilt leaf manifest does not describe current source: "
                f"manifest={leaf_manifest} manifest_sfp={manifest_source_fingerprint} "
                f"source_sfp={source_fingerprint(leaf_path)}\n{leaf_manifest_text}\n"
                f"stderr:\n{second.stderr}"
            )

        if first.returncode != 0 or second.returncode != 0:
            raise RuntimeError("vj run did not complete successfully")

        native_path = tmp_root / "leaf-native"
        native_build = subprocess.run(
            [str(binary), "build", str(entry_path), "--emit", "exe", "-o", str(native_path)],
            capture_output=True,
            text=True,
            env=environment,
        )
        if native_build.returncode != 0 or not native_path.is_file():
            raise RuntimeError(
                f"native dirty-closure fixture failed to build:\n"
                f"{native_build.stdout}{native_build.stderr}"
            )
        native_run = subprocess.run(
            [str(native_path)], capture_output=True, text=True, env=environment
        )
        if native_run.returncode != 0:
            raise RuntimeError(
                f"native dirty-closure fixture failed to run:\n"
                f"{native_run.stdout}{native_run.stderr}"
            )

        print(
            "verified leaf dirty closure rebuilds only "
            f"{canonical_path(leaf_path)}: reused={reused_count} rebuilt={rebuilt_count}; "
            f"semantic_ms={timings['semantic']:.2f} ir_ms={timings['ir']:.2f} "
            f"bytecode_ms={timings['bytecode']:.2f}; VM=0 native=0"
        )

    return 0


if __name__ == "__main__":
    raise SystemExit(main())

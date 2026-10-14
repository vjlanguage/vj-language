#!/usr/bin/env python3

import os
import re
import shutil
import subprocess
import sys
import tempfile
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


def run_vj(binary: Path, entry_path: Path, cache_dir: Path) -> subprocess.CompletedProcess[str]:
    env = os.environ.copy()
    env["VJ_RUN_CACHE_DIR"] = str(cache_dir)
    return subprocess.run(
        [str(binary), "run", str(entry_path)],
        check=True,
        capture_output=True,
        text=True,
        env=env,
    )


def find_single_entry_manifest(cache_dir: Path) -> Path:
    manifests = sorted(cache_dir.glob("*/entry.manifest"))
    if len(manifests) != 1:
        raise RuntimeError(
            f"expected exactly one entry.manifest below {cache_dir}, found {len(manifests)}"
        )
    return manifests[0]


def parse_module_manifest(manifest_path: Path) -> dict[str, str]:
    parsed: dict[str, str] = {}
    for raw_line in manifest_path.read_text(encoding="utf-8").splitlines():
        parts = raw_line.split("\t", 1)
        if len(parts) == 2:
            parsed[parts[0]] = parts[1]
    return parsed


def find_module_artifact(entry_manifest: Path, canonical_module_path: str) -> Path:
    modules_dir = entry_manifest.parent / "modules"
    for manifest_path in sorted(modules_dir.glob("*.manifest")):
        parsed = parse_module_manifest(manifest_path)
        if parsed.get("path") == canonical_module_path:
            artifact = parsed.get("artifact")
            if not artifact:
                raise RuntimeError(f"module manifest missing artifact path: {manifest_path}")
            return Path(artifact)
    raise RuntimeError(
        f"no module manifest in {modules_dir} records canonical path {canonical_module_path}"
    )


def main() -> int:
    repo_root = Path(__file__).resolve().parent.parent.parent
    binary = Path(os.environ["VJ_ARTIFACT_ROOT"]) / "bin/vj"
    fixture_dir = repo_root / "tests/module/workstream2"

    if not binary.exists():
        print(f"missing binary: {binary}", file=sys.stderr)
        return 1

    with tempfile.TemporaryDirectory(prefix="stage12_2_module_cache_") as tmpdir:
        tmp_root = Path(tmpdir)
        fixture_copy = tmp_root / "fixture"
        cache_dir = tmp_root / "cache"
        copy_fixture_tree(fixture_dir, fixture_copy)

        entry_path = fixture_copy / "testModuleDiamondImport.vj"
        leaf_path = fixture_copy / "diamondLeaf.vj"
        canonical_leaf = str(leaf_path.resolve())

        first = run_vj(binary, entry_path, cache_dir)
        entry_manifest = find_single_entry_manifest(cache_dir)
        leaf_artifact = find_module_artifact(entry_manifest, canonical_leaf)
        if not leaf_artifact.is_file():
            raise RuntimeError(f"expected cached leaf bytecode artifact to exist: {leaf_artifact}")

        initial_leaf_mtime = leaf_artifact.stat().st_mtime_ns
        linked_artifact = entry_manifest.parent / "linked" / "entry.vjbc"
        if not linked_artifact.is_file():
            raise RuntimeError(f"expected linked entry artifact to exist: {linked_artifact}")
        linked_artifact.unlink()

        second = run_vj(binary, entry_path, cache_dir)
        second_leaf_mtime = leaf_artifact.stat().st_mtime_ns
        if second_leaf_mtime != initial_leaf_mtime:
            raise RuntimeError(
                "unchanged leaf module bytecode artifact was rewritten instead of reused: "
                f"{leaf_artifact}"
            )

        match = re.search(
            r"Module bytecode cache ready \(reused=(\d+), rebuilt=(\d+),",
            second.stdout,
        )
        if not match:
            raise RuntimeError("run output did not report per-module bytecode cache statistics")
        reused_count = int(match.group(1))
        rebuilt_count = int(match.group(2))
        if rebuilt_count != 0:
            raise RuntimeError(
                "unchanged rerun rebuilt module bytecode unexpectedly: "
                f"reused={reused_count} rebuilt={rebuilt_count}"
            )
        if reused_count == 0:
            raise RuntimeError("unchanged rerun reported zero reused module bytecode artifacts")

        if "Phase 2c: Preparing per-module bytecode cache..." not in second.stdout:
            raise RuntimeError("run output did not execute the per-module cache preparation phase")

        print(
            "verified unchanged module bytecode reuse for "
            f"{canonical_leaf}; per-module cache reported reused={reused_count} rebuilt=0"
        )

    return 0


if __name__ == "__main__":
    raise SystemExit(main())

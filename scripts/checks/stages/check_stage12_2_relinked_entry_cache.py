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
    modules_dir = entry_manifest.parent.parent / "shared-modules"
    for manifest_path in sorted(modules_dir.glob("*.manifest")):
        parsed = parse_module_manifest(manifest_path)
        recorded_path = parsed.get("path")
        if recorded_path and os.path.realpath(recorded_path) == os.path.realpath(canonical_module_path):
            artifact = parsed.get("artifact")
            if not artifact:
                raise RuntimeError(f"module manifest missing artifact path: {manifest_path}")
            return Path(artifact)
    raise RuntimeError(
        f"no module manifest in {modules_dir} records canonical path {canonical_module_path}"
    )


def parse_cache_stats(stdout: str) -> tuple[int, int]:
    match = re.search(r"Initial module graph ready \(rebuilt=(\d+), reused=(\d+),", stdout)
    if match:
        return int(match.group(2)), int(match.group(1))
    match = re.search(r"Module graph ready \(.*rebuilt=(\d+), reused=(\d+)\)", stdout)
    if match:
        return int(match.group(2)), int(match.group(1))
    match = re.search(r"Module bytecode cache ready \(reused=(\d+), rebuilt=(\d+),", stdout)
    if not match:
        raise RuntimeError("run output did not report per-module bytecode cache statistics")
    return int(match.group(1)), int(match.group(2))


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    binary = Path(os.environ["VJ_ARTIFACT_ROOT"]) / "bin/vj"
    fixture_dir = repo_root / "tests/module/workstream2"

    if not binary.exists():
        print(f"missing binary: {binary}", file=sys.stderr)
        return 1

    with tempfile.TemporaryDirectory(prefix="stage12_2_relink_cache_") as tmpdir:
        tmp_root = Path(tmpdir)
        fixture_copy = tmp_root / "fixture"
        cache_dir = tmp_root / "cache"
        copy_fixture_tree(fixture_dir, fixture_copy)

        entry_path = fixture_copy / "testModuleDiamondImport.vj"
        entry_module_path = fixture_copy / "testModuleDiamondImport.vj"
        diamond_entry_path = fixture_copy / "diamondEntry.vj"
        leaf_path = fixture_copy / "diamondLeaf.vj"

        first = run_vj(binary, entry_path, cache_dir)
        entry_manifest = find_single_entry_manifest(cache_dir)
        linked_artifact = entry_manifest.parent / "linked" / "entry.vjbc"
        if not linked_artifact.is_file():
            raise RuntimeError(f"expected linked entry artifact to exist: {linked_artifact}")

        # macOS may expose the same temporary directory as /var and
        # /private/var; the runtime records the real path, so compare against
        # that canonical spelling rather than the lexical temp-directory path.
        entry_canonical_path = os.path.realpath(entry_module_path)
        diamond_entry_canonical_path = os.path.realpath(diamond_entry_path)
        leaf_canonical_path = os.path.realpath(leaf_path)
        entry_artifact = find_module_artifact(entry_manifest, entry_canonical_path)
        diamond_entry_artifact = find_module_artifact(entry_manifest, diamond_entry_canonical_path)
        leaf_artifact = find_module_artifact(entry_manifest, leaf_canonical_path)
        if not entry_artifact.is_file() or not diamond_entry_artifact.is_file() or not leaf_artifact.is_file():
            raise RuntimeError("expected entry, diamondEntry, and diamondLeaf module artifacts to exist")

        initial_linked_mtime = linked_artifact.stat().st_mtime_ns
        initial_entry_mtime = entry_artifact.stat().st_mtime_ns
        initial_diamond_entry_mtime = diamond_entry_artifact.stat().st_mtime_ns
        initial_leaf_mtime = leaf_artifact.stat().st_mtime_ns

        original_source = diamond_entry_path.read_text(encoding="utf-8")
        diamond_entry_path.write_text(
            original_source.replace(
                "export func diamondValue() -> int {\n    return leftValue() + rightValue();\n}\n",
                "export func diamondValue() -> int {\n    let left = leftValue();\n    let right = rightValue();\n    return left + right;\n}\n",
            ),
            encoding="utf-8",
        )

        second = run_vj(binary, entry_path, cache_dir)
        reused_count, rebuilt_count = parse_cache_stats(second.stdout)
        if reused_count <= 0 or rebuilt_count <= 0:
            raise RuntimeError(
                "expected mixed module reuse/rebuild during relink run, "
                f"got reused={reused_count} rebuilt={rebuilt_count}"
            )
        if (
            "Phase 3: Relinking entry bytecode from module cache..." not in second.stdout
            and "Entry relink complete (" not in second.stdout
        ):
            raise RuntimeError("run output did not execute the entry relink phase")

        second_entry_manifest = find_single_entry_manifest(cache_dir)
        second_linked_artifact = second_entry_manifest.parent / "linked" / "entry.vjbc"
        second_entry_artifact = find_module_artifact(
            second_entry_manifest, entry_canonical_path
        )
        second_diamond_entry_artifact = find_module_artifact(
            second_entry_manifest, diamond_entry_canonical_path
        )
        second_leaf_artifact = find_module_artifact(second_entry_manifest, leaf_canonical_path)

        if second_linked_artifact.stat().st_mtime_ns <= initial_linked_mtime:
            raise RuntimeError("linked entry artifact was not rewritten during relink run")
        if second_diamond_entry_artifact.stat().st_mtime_ns <= initial_diamond_entry_mtime:
            raise RuntimeError("changed module bytecode artifact was not rebuilt before relink")
        if second_entry_artifact.stat().st_mtime_ns != initial_entry_mtime:
            raise RuntimeError("unchanged entry module bytecode artifact was rewritten unexpectedly")
        if second_leaf_artifact.stat().st_mtime_ns != initial_leaf_mtime:
            raise RuntimeError("unchanged leaf module bytecode artifact was rewritten unexpectedly")

        if first.returncode != 0 or second.returncode != 0:
            raise RuntimeError("vj run did not complete successfully")

        print(
            "verified relinked entry execution from mixed module cache artifacts: "
            f"reused={reused_count} rebuilt={rebuilt_count}"
        )

    return 0


if __name__ == "__main__":
    raise SystemExit(main())

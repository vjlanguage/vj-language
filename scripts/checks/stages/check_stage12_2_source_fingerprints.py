#!/usr/bin/env python3

import os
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


def parse_source_fingerprints(meta_path: Path) -> dict[str, str]:
    fingerprints: dict[str, str] = {}
    for line in meta_path.read_text(encoding="utf-8").splitlines():
        parts = line.split("\t")
        if len(parts) == 3 and parts[0] == "sfp":
            fingerprints[parts[1]] = parts[2]
    return fingerprints


def run_vj(binary: Path, entry_path: Path, cache_dir: Path) -> None:
    env = os.environ.copy()
    env["VJ_RUN_CACHE_DIR"] = str(cache_dir)
    subprocess.run([str(binary), "run", str(entry_path)], check=True, env=env)


def find_single_manifest(cache_dir: Path) -> Path:
    manifests = sorted(cache_dir.glob("*/entry.manifest"))
    if len(manifests) != 1:
        raise RuntimeError(
            f"expected exactly one entry.manifest below {cache_dir}, found {len(manifests)}"
        )
    return manifests[0]


def copy_fixture_tree(src_dir: Path, dst_dir: Path) -> None:
    dst_dir.mkdir(parents=True, exist_ok=True)
    for name in REQUIRED_FILES:
        shutil.copy2(src_dir / name, dst_dir / name)


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    binary = Path(os.environ["VJ_ARTIFACT_ROOT"]) / "bin/vj"
    fixture_dir = repo_root / "tests/module/workstream2"

    if not binary.exists():
        print(f"missing binary: {binary}", file=sys.stderr)
        return 1

    with tempfile.TemporaryDirectory(prefix="stage12_2_sfp_") as tmpdir:
        tmp_root = Path(tmpdir)
        fixture_copy = tmp_root / "fixture"
        cache_dir = tmp_root / "cache"
        copy_fixture_tree(fixture_dir, fixture_copy)
        entry_path = fixture_copy / "testModuleDiamondImport.vj"
        leaf_path = fixture_copy / "diamondLeaf.vj"

        run_vj(binary, entry_path, cache_dir)
        initial = parse_source_fingerprints(find_single_manifest(cache_dir))

        run_vj(binary, entry_path, cache_dir)
        unchanged = parse_source_fingerprints(find_single_manifest(cache_dir))
        if initial != unchanged:
            raise RuntimeError("unchanged rerun altered persisted source fingerprints")

        leaf_path.write_text(
            leaf_path.read_text(encoding="utf-8") + "\n// Stage12.2 source fingerprint probe\n",
            encoding="utf-8",
        )

        run_vj(binary, entry_path, cache_dir)
        changed = parse_source_fingerprints(find_single_manifest(cache_dir))

        if set(initial) != set(changed):
            raise RuntimeError("module fingerprint key set changed after leaf edit")

        changed_paths = sorted(path for path, value in changed.items() if initial.get(path) != value)
        expected_leaf = str(leaf_path.resolve())
        if changed_paths != [expected_leaf]:
            raise RuntimeError(
                "expected only the edited leaf module fingerprint to change; "
                f"got {changed_paths!r}"
            )

        print(f"verified source fingerprints for {len(initial)} modules; changed only {expected_leaf}")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())

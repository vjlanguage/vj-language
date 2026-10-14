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

INITIAL_LEAF_SOURCE = """export func sharedValue() -> int {
    return 10;
}

export func sharedProbe() -> int {
    return 11;
}
"""

IMPLEMENTATION_ONLY_LEAF_SOURCE = """export func sharedValue() -> int {
    let base = 8;
    return base + 2;
}

export func sharedProbe() -> int {
    let marker = 5;
    return marker + 6;
}
"""

API_CHANGED_LEAF_SOURCE = """export func sharedValue() -> int {
    let base = 8;
    return base + 2;
}

export func sharedProbe(offset: int) -> int {
    return 11 + offset;
}
"""


def parse_export_api_fingerprints(meta_path: Path) -> dict[str, str]:
    fingerprints: dict[str, str] = {}
    for line in meta_path.read_text(encoding="utf-8").splitlines():
        parts = line.split("\t")
        if len(parts) == 3 and parts[0] == "afp":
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

    with tempfile.TemporaryDirectory(prefix="stage12_2_afp_") as tmpdir:
        tmp_root = Path(tmpdir)
        fixture_copy = tmp_root / "fixture"
        cache_dir = tmp_root / "cache"
        copy_fixture_tree(fixture_dir, fixture_copy)
        entry_path = fixture_copy / "testModuleDiamondImport.vj"
        leaf_path = fixture_copy / "diamondLeaf.vj"

        leaf_path.write_text(INITIAL_LEAF_SOURCE, encoding="utf-8")
        run_vj(binary, entry_path, cache_dir)
        initial = parse_export_api_fingerprints(find_single_manifest(cache_dir))

        leaf_path.write_text(IMPLEMENTATION_ONLY_LEAF_SOURCE, encoding="utf-8")
        run_vj(binary, entry_path, cache_dir)
        implementation_only = parse_export_api_fingerprints(find_single_manifest(cache_dir))

        if set(initial) != set(implementation_only):
            raise RuntimeError("module API fingerprint key set changed after implementation-only edit")

        implementation_changed = sorted(
            path for path, value in implementation_only.items() if initial.get(path) != value
        )
        if implementation_changed:
            raise RuntimeError(
                "implementation-only edit unexpectedly changed exported-API fingerprints: "
                f"{implementation_changed!r}"
            )

        leaf_path.write_text(API_CHANGED_LEAF_SOURCE, encoding="utf-8")
        run_vj(binary, entry_path, cache_dir)
        api_changed = parse_export_api_fingerprints(find_single_manifest(cache_dir))

        if set(initial) != set(api_changed):
            raise RuntimeError("module API fingerprint key set changed after exported-signature edit")

        changed_paths = sorted(path for path, value in api_changed.items() if initial.get(path) != value)
        expected_leaf = str(leaf_path.resolve())
        if changed_paths != [expected_leaf]:
            raise RuntimeError(
                "expected only the edited leaf module API fingerprint to change; "
                f"got {changed_paths!r}"
            )

        print(
            "verified exported-API fingerprints for "
            f"{len(initial)} modules; implementation-only edits stayed stable and "
            f"only {expected_leaf} changed after an exported-signature edit"
        )

    return 0


if __name__ == "__main__":
    raise SystemExit(main())

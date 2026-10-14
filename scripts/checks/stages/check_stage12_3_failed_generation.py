#!/usr/bin/env python3

import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path


def snapshot_files(root: Path) -> dict[str, bytes]:
    return {
        str(path.relative_to(root)): path.read_bytes()
        for path in sorted(root.rglob("*"))
        if path.is_file()
    }


def run_vj(binary: Path, entry: Path, cache_dir: Path) -> subprocess.CompletedProcess[str]:
    env = os.environ.copy()
    env["VJ_RUN_CACHE_DIR"] = str(cache_dir)
    return subprocess.run(
        [str(binary), "run", str(entry)],
        check=False,
        capture_output=True,
        text=True,
        env=env,
    )


def main() -> int:
    repo_root = Path(__file__).resolve().parent.parent.parent
    binary = Path(os.environ["VJ_ARTIFACT_ROOT"]) / "bin/vj"
    fixture_source = repo_root / "tests/module/workstream2"
    required_files = [
        "testModuleDiamondImport.vj",
        "diamondEntry.vj",
        "diamondLeaf.vj",
        "diamondLeft.vj",
        "diamondRight.vj",
    ]

    if not binary.is_file():
        print(f"missing binary: {binary}", file=sys.stderr)
        return 1

    with tempfile.TemporaryDirectory(prefix="stage12_3_failed_generation_") as tmpdir:
        root = Path(tmpdir)
        fixture = root / "fixture"
        cache = root / "cache"
        fixture.mkdir()
        for name in required_files:
            shutil.copy2(fixture_source / name, fixture / name)

        entry = fixture / "testModuleDiamondImport.vj"
        first = run_vj(binary, entry, cache)
        if first.returncode != 0:
            print(first.stdout, end="")
            print(first.stderr, file=sys.stderr, end="")
            raise RuntimeError("initial cache generation failed")

        before = snapshot_files(cache)
        leaf = fixture / "diamondLeaf.vj"
        leaf.write_text(leaf.read_text(encoding="utf-8") + "\nfunc {\n", encoding="utf-8")
        failed = run_vj(binary, entry, cache)
        if failed.returncode == 0:
            raise RuntimeError("invalid source unexpectedly produced a successful generation")

        after = snapshot_files(cache)
        if before != after:
            changed = sorted(set(before) | set(after))
            changed = [name for name in changed if before.get(name) != after.get(name)]
            raise RuntimeError(f"failed generation changed cache files: {changed}")

        leftovers = sorted(path for path in cache.rglob("*") if path.suffix in {".tmp", ".bak"})
        if leftovers:
            raise RuntimeError(f"failed generation left transaction files: {leftovers}")

        print("verified failed generation preserves the previous module cache generation")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

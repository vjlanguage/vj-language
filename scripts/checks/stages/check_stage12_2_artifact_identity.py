#!/usr/bin/env python3

import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path


FIXTURE_FILES = [
    "testModuleDiamondImport.vj",
    "diamondEntry.vj",
    "diamondLeaf.vj",
    "diamondLeft.vj",
    "diamondRight.vj",
]


def copy_fixture_tree(source: Path, destination: Path) -> None:
    destination.mkdir(parents=True, exist_ok=True)
    for name in FIXTURE_FILES:
        shutil.copy2(source / name, destination / name)


def run_vj(binary: Path, entry: Path, cache: Path) -> subprocess.CompletedProcess[str]:
    environment = os.environ.copy()
    environment["VJ_RUN_CACHE_DIR"] = str(cache)
    return subprocess.run(
        [str(binary), "run", "--prepare-module-cache", str(entry)],
        check=True,
        capture_output=True,
        text=True,
        env=environment,
    )


def cache_stats(output: str) -> tuple[int, int]:
    if "Reusing cached bytecode" in output:
        return 1, 0
    patterns = [
        r"Initial module graph ready \(rebuilt=(\d+), reused=(\d+),",
        r"Module graph ready \(.*rebuilt=(\d+), reused=(\d+)\)",
        r"Split images ready \(.*rebuilt=(\d+), reused=(\d+),",
        r"Direct-run module cache ready \(rebuilt=(\d+), reused=(\d+)\)",
        r"Module bytecode cache ready \(reused=(\d+), rebuilt=(\d+),",
        r"Module bytecode cache ready \(.*?reused=(\d+), rebuilt=(\d+),",
    ]
    for pattern in patterns:
        match = re.search(pattern, output)
        if match:
            if pattern.startswith(r"Module bytecode"):
                return int(match.group(1)), int(match.group(2))
            return int(match.group(2)), int(match.group(1))
    raise RuntimeError("run output did not report module cache statistics")


def main() -> int:
    artifact_root = os.environ.get("VJ_ARTIFACT_ROOT")
    if not artifact_root:
        print("VJ_ARTIFACT_ROOT is required", file=sys.stderr)
        return 1

    source_binary = Path(artifact_root) / "bin/vj"
    fixture_source = Path(__file__).resolve().parents[3] / "tests/module/workstream2"
    if not source_binary.is_file():
        print(f"missing binary: {source_binary}", file=sys.stderr)
        return 1

    with tempfile.TemporaryDirectory(prefix="stage12_2_artifact_identity_") as temporary:
        root = Path(temporary)
        fixture = root / "fixture"
        cache = root / "cache"
        artifact_a = root / "artifact-a"
        artifact_b = root / "artifact-b"
        copy_fixture_tree(fixture_source, fixture)
        shutil.copytree(source_binary.parent.parent, artifact_a)
        shutil.copytree(source_binary.parent.parent, artifact_b)
        binary_a = artifact_a / "bin/vj"
        binary_b = artifact_b / "bin/vj"
        binary_b.write_bytes(binary_b.read_bytes() + b"\nVJ artifact identity probe\n")
        entry = fixture / "testModuleDiamondImport.vj"

        first = run_vj(binary_a, entry, cache)
        _, first_rebuilt = cache_stats(first.stdout)
        if first_rebuilt == 0:
            raise RuntimeError("initial run unexpectedly rebuilt no modules")

        before_touch = run_vj(binary_a, entry, cache)
        touch_reused, touch_rebuilt = cache_stats(before_touch.stdout)
        if touch_rebuilt != 0 or touch_reused == 0:
            raise RuntimeError(
                "same compiler content did not reuse the module cache: "
                f"reused={touch_reused} rebuilt={touch_rebuilt}"
            )

        stat = binary_a.stat()
        os.utime(binary_a, ns=(stat.st_atime_ns, stat.st_mtime_ns + 10_000_000_000))
        timestamp_only = run_vj(binary_a, entry, cache)
        timestamp_reused, timestamp_rebuilt = cache_stats(timestamp_only.stdout)
        if timestamp_rebuilt != 0 or timestamp_reused == 0:
            raise RuntimeError(
                "compiler timestamp-only change invalidated the module cache: "
                f"reused={timestamp_reused} rebuilt={timestamp_rebuilt}"
            )

        changed_binary = run_vj(binary_b, entry, cache)
        changed_reused, changed_rebuilt = cache_stats(changed_binary.stdout)
        if changed_rebuilt != 5 or changed_reused != 0:
            raise RuntimeError(
                "compiler content change did not invalidate exactly the local module closure: "
                f"reused={changed_reused} rebuilt={changed_rebuilt}"
            )

        print(
            "verified compiler artifact identity: unchanged bytes and timestamp-only changes "
            "reused the cache; changed compiler bytes rebuilt it"
        )

    return 0


if __name__ == "__main__":
    raise SystemExit(main())

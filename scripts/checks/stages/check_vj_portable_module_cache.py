#!/usr/bin/env python3
"""Prove that package module artifacts survive source-root and cache relocation."""

from __future__ import annotations

import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile


SUMMARY = re.compile(r"reused=(\d+), rebuilt=(\d+)")


def write_project(root: Path, value: int) -> Path:
    (root / "engine/vj/cpp/std").mkdir(parents=True, exist_ok=True)
    package = root / "stdlib/demo"
    package.mkdir(parents=True, exist_ok=True)
    (package / "leaf.vj").write_text(
        f"export func portableValue() -> int {{ return {value}; }}\n",
        encoding="utf-8",
    )
    entry = root / "entry.vj"
    entry.write_text(
        'import { portableValue } from "demo/leaf";\n'
        "func main() -> int { return portableValue() == 7 ? 0 : 1; }\n",
        encoding="utf-8",
    )
    return entry


def prepare(binary: Path, entry: Path, cache: Path) -> tuple[int, int, str]:
    environment = os.environ.copy()
    environment["VJ_RUN_CACHE_DIR"] = str(cache)
    result = subprocess.run(
        [str(binary), "run", "--prepare-module-cache", str(entry)],
        cwd=entry.parent,
        env=environment,
        capture_output=True,
        text=True,
        check=False,
    )
    output = result.stdout + result.stderr
    if result.returncode != 0:
        raise RuntimeError(f"module-cache preparation failed:\n{output}")
    matches = SUMMARY.findall(output)
    if not matches:
        raise RuntimeError(f"module-cache summary missing:\n{output}")
    reused, rebuilt = (int(value) for value in matches[-1])
    return reused, rebuilt, output


def main() -> int:
    artifact_root = os.environ.get("VJ_ARTIFACT_ROOT")
    if not artifact_root:
        print("VJ_ARTIFACT_ROOT is required", file=sys.stderr)
        return 1
    binary = Path(artifact_root) / "bin/vj"
    if not binary.is_file():
        print(f"missing VJ binary: {binary}", file=sys.stderr)
        return 1

    with tempfile.TemporaryDirectory(prefix="vj-portable-module-cache-") as temporary:
        temporary_root = Path(temporary)
        source_a = temporary_root / "install-a"
        source_b = temporary_root / "install-b"
        cache_a = temporary_root / "cache-a"
        cache_b = temporary_root / "cache-b"
        entry_a = write_project(source_a, 7)
        entry_b = write_project(source_b, 7)

        reused_a, rebuilt_a, _ = prepare(binary, entry_a, cache_a)
        if reused_a != 0 or rebuilt_a != 2:
            raise RuntimeError(
                f"initial package cache expected reused=0 rebuilt=2, got "
                f"reused={reused_a} rebuilt={rebuilt_a}"
            )

        shutil.move(cache_a, cache_b)
        reused_b, rebuilt_b, output_b = prepare(binary, entry_b, cache_b)
        if reused_b != 1 or rebuilt_b != 1:
            raise RuntimeError(
                "relocated package artifact was not reused; expected only the new entry "
                f"to rebuild, got reused={reused_b} rebuilt={rebuilt_b}:\n{output_b}"
            )

        manifests = list((cache_b / "shared-modules").glob("*.manifest"))
        package_manifests = [
            manifest
            for manifest in manifests
            if "identity\tpackage/demo/leaf" in manifest.read_text(encoding="utf-8")
        ]
        if len(package_manifests) != 1:
            raise RuntimeError(
                f"expected one logical package manifest, found {len(package_manifests)}"
            )
        package_manifest = package_manifests[0].read_text(encoding="utf-8")
        if (
            "artifact-key\t" not in package_manifest
            or "bfp\t" not in package_manifest
            or "artifact\t" in package_manifest
        ):
            raise RuntimeError("portable manifest still owns an absolute artifact path")

        package_bytecode = package_manifests[0].with_suffix(".vjbc")
        corrupted = bytearray(package_bytecode.read_bytes())
        if not corrupted:
            raise RuntimeError("portable package bytecode is unexpectedly empty")
        corrupted[-1] ^= 0xFF
        package_bytecode.write_bytes(corrupted)
        _, rebuilt_corrupt, output_corrupt = prepare(binary, entry_b, cache_b)
        if rebuilt_corrupt == 0:
            raise RuntimeError(
                "corrupted package bytecode passed content-fingerprint validation:\n"
                + output_corrupt
            )

        write_project(source_b, 8)
        reused_changed, rebuilt_changed, output_changed = prepare(binary, entry_b, cache_b)
        if rebuilt_changed == 0:
            raise RuntimeError(
                "changed package source reused stale bytecode instead of rebuilding:\n"
                + output_changed
            )

    print("VJ portable module cache: PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

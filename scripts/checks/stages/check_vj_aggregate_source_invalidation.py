#!/usr/bin/env python3
"""Verify that an owned stdlib source edit invalidates a warm split cache."""

from __future__ import annotations

import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time


def run(binary: Path, cwd: Path, entry: Path, cache: Path,
        semantic: Path, aggregate: Path, stdlib: Path) -> str:
    environment = os.environ.copy()
    environment.update(
        {
            "VJ_RUN_CACHE_DIR": str(cache),
            "VJ_STDLIB_PATH": str(stdlib / "std"),
            "VJ_STDLIB_SEMANTIC_PACK": str(semantic),
            "VJ_STDLIB_BYTECODE_AGGREGATE": str(aggregate),
            "VJ_RUN_AUTO_IMAGE": "0",
            "VJ_RUN_CACHE_DEBUG": "1",
        }
    )
    result = subprocess.run(
        [str(binary), "run", str(entry)], cwd=cwd, env=environment,
        capture_output=True, text=True, check=False, timeout=60,
    )
    output = result.stdout + result.stderr
    if result.returncode != 0:
        raise RuntimeError(f"VJ aggregate source invalidation run failed:\n{output}")
    return output


def wait_for_entry_manifest(cache: Path) -> Path:
    deadline = time.monotonic() + 60.0
    while time.monotonic() < deadline:
        manifests = list(cache.glob("*/entry.manifest"))
        locks = list(cache.glob("*/.prewarm.lock"))
        if manifests and not locks:
            return manifests[0]
        time.sleep(0.1)
    raise RuntimeError(f"prewarm did not publish an entry manifest: {cache}")


def main() -> int:
    artifact = os.environ.get("VJ_ARTIFACT_ROOT")
    if not artifact:
        print("VJ_ARTIFACT_ROOT is required", file=sys.stderr)
        return 1
    artifact_root = Path(artifact)
    source_binary = artifact_root / "bin/vj"
    source_stdlib = artifact_root / "stdlib"
    source_pack_root = artifact_root / "lib/vj-module-pack"
    source_pack = source_pack_root / "semantic-interface.vjsi"
    source_aggregate = source_pack_root / "stdlib-express-aggregate.vjbc"
    required = (source_binary, source_stdlib, source_pack, source_aggregate)
    for path in required:
        if not path.exists():
            raise RuntimeError(f"missing installed aggregate input: {path}")

    with tempfile.TemporaryDirectory(prefix="vj-aggregate-invalidation-") as temporary:
        root = Path(temporary)
        install = root / "install"
        (install / "bin").mkdir(parents=True)
        (install / "lib").mkdir(parents=True)
        shutil.copy2(source_binary, install / "bin" / source_binary.name)
        for library in artifact_root.glob("lib/*.dylib"):
            shutil.copy2(library, install / "lib" / library.name)
        shutil.copytree(source_stdlib, install / "stdlib")
        shutil.copytree(source_pack_root, install / "lib" / "vj-module-pack")

        binary = install / "bin" / source_binary.name
        stdlib = install / "stdlib"
        pack = install / "lib" / "vj-module-pack"
        semantic = pack / source_pack.name
        aggregate = pack / source_aggregate.name
        entry = install / "entry.vj"
        entry.write_text(
            'import { createApp } from "vj-express/app";\n'
            "func main() -> int { let _ = createApp(); return 0; }\n",
            encoding="utf-8",
        )
        cache = root / "cache"

        cold = run(binary, install, entry, cache, semantic, aggregate, stdlib)
        wait_for_entry_manifest(cache)
        warm = run(binary, install, entry, cache, semantic, aggregate, stdlib)
        if "Run cache artifact:" not in warm or "Phase 1: Parsing source file" in warm:
            raise RuntimeError(f"warm cache was not selected:\n{warm}")

        probe = stdlib / "express" / "app.vj"
        original = probe.read_bytes()
        try:
            probe.write_bytes(original + b"\n")
            stale = run(binary, install, entry, cache, semantic, aggregate, stdlib)
        finally:
            probe.write_bytes(original)
        if "Run cache artifact:" in stale or "Phase 1: Reusing cached bytecode" in stale:
            raise RuntimeError(
                "changed stdlib source was accepted by the old aggregate-owned cache:\n"
                f"{stale}"
            )
        if "Semantic interface pack rejected" not in stale:
            raise RuntimeError(
                "changed stdlib source did not reject the authenticated interface pack:\n"
                f"{stale}"
            )
        print("VJ aggregate-owned source invalidation: PASS")
        print(f"cold cache manifest: {wait_for_entry_manifest(cache)}")
        print("warm cache rejected after stdlib source edit")
        return 0


if __name__ == "__main__":
    raise SystemExit(main())

#!/usr/bin/env python3
"""Check that the release uses one self-contained VJ runtime boundary."""

from __future__ import annotations

from pathlib import Path
import sys


def main() -> int:
    root = Path(__file__).resolve().parents[3]
    manifest = (root / "scripts/build/release/stage_manifest.sh").read_text(encoding="utf-8")
    staging = (root / "scripts/build/release/stage_artifacts.sh").read_text(encoding="utf-8")
    failures: list[str] = []

    for text, label in ((manifest, "stage manifest"), (staging, "stage implementation")):
        if "release_llvm_backend_library_for_target" in text:
            failures.append(f"{label} still owns a split LLVM backend library")
        if "libvj_core" in text:
            failures.append(f"{label} still stages a split libvj_core")
        if "vj_dylib_open" in text or "libvj_llvm_backend" in text:
            failures.append(f"{label} still references the retired dynamic backend")

    if "release_static_libraries=()" not in manifest:
        failures.append("release manifest does not declare an empty split-library set")
    if "stage_llvm_runtime()" not in staging or "ld64.lld" not in staging:
        failures.append("stage implementation does not validate the bundled linker boundary")

    if failures:
        for failure in failures:
            print(f"release LLVM backend contract failed: {failure}", file=sys.stderr)
        return 1
    print("release LLVM backend contract passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

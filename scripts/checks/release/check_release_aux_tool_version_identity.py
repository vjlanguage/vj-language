#!/usr/bin/env python3
"""Compare the installed auxiliary CLI versions with the canonical release tag."""

from __future__ import annotations

import os
from pathlib import Path
import re
import subprocess


TOOLS = ("vjfmt", "vjpm", "vjdoc", "vjls")


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    match = re.search(
        r'^#define\s+VJ_RELEASE_TAG\s+"([^"]+)"\s*$',
        (repo_root / "include/vj/version.hpp").read_text(),
        re.MULTILINE,
    )
    if not match or not os.environ.get("VJ_ARTIFACT_ROOT"):
        print("VJ_RELEASE_TAG and VJ_ARTIFACT_ROOT are required")
        return 1

    failed = False
    binaries = Path(os.environ["VJ_ARTIFACT_ROOT"]) / "bin"
    for name in TOOLS:
        path = binaries / name
        if not path.is_file():
            print(f"Missing auxiliary tool: {path}")
            failed = True
            continue
        result = subprocess.run(
            [str(path), "--version"], capture_output=True, text=True, check=False
        )
        lines = result.stdout.splitlines()
        expected = f"{name} {match[1]}"
        actual = lines[0] if lines else ""
        if name == "vjls":
            expected = f"{name} {match[1].removeprefix('v')}"
            actual = " ".join(actual.split()[:2])
        if result.returncode or actual != expected:
            print(f"{path} --version: expected {expected!r}, got {result.stdout!r} {result.stderr!r}")
            failed = True
        else:
            print(lines[0])
    return int(failed)


if __name__ == "__main__":
    raise SystemExit(main())

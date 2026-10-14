#!/usr/bin/env python3
"""Fail if an executable repository shell script bypasses the VJ build guard."""

from __future__ import annotations

import re
import subprocess
import sys
from pathlib import Path


DIRECT_BUILD = re.compile(r"(?:^|[;&(]\s*)(?:[A-Za-z_][A-Za-z0-9_]*=\S+\s+)*zig\s+build(?:\s|$)")
MAKE_DIRECT_BUILD = re.compile(r"\$\(ZIG\)\s+build(?:\s|$)")
PYTHON_DIRECT_BUILD = re.compile(
    r"subprocess\.run\(\s*\[\s*['\"]zig['\"]\s*,\s*['\"]build['\"]",
    re.MULTILINE,
)
ALLOWED = ("run_cmd zig build", "run_cmd_in_dir ")


def main() -> int:
    root = Path(__file__).resolve().parents[3]
    result = subprocess.run(
        [
            "git",
            "ls-files",
            "--cached",
            "--others",
            "--exclude-standard",
            "--",
            "scripts",
            "tests",
            "tools",
            "vjblog",
        ],
        cwd=root,
        check=True,
        text=True,
        capture_output=True,
    )
    violations: list[str] = []
    makefile = root / "Makefile"
    if makefile.exists():
        for line_number, line in enumerate(makefile.read_text(encoding="utf-8", errors="replace").splitlines(), 1):
            stripped = line.strip()
            if stripped.startswith("#"):
                continue
            if MAKE_DIRECT_BUILD.search(line) and "with_vj_build_lock.py --" not in line:
                violations.append(f"Makefile:{line_number}: {stripped}")
    for name in result.stdout.splitlines():
        path = root / name
        if path.suffix != ".sh" or "/archive/" in name or "/vendor/" in name:
            continue
        try:
            path_text = path.read_text(encoding="utf-8", errors="replace")
            mode = path.stat().st_mode
        except FileNotFoundError:
            continue
        if path.suffix == ".py":
            for match in PYTHON_DIRECT_BUILD.finditer(path_text):
                line_number = path_text.count("\n", 0, match.start()) + 1
                violations.append(f"{path.relative_to(root)}:{line_number}: direct subprocess zig build")
            continue
        if not mode & 0o111:
            continue
        for line_number, line in enumerate(path_text.splitlines(), 1):
            stripped = line.strip()
            if stripped.startswith("#") or stripped.startswith(("echo ", "printf ")):
                continue
            if DIRECT_BUILD.search(line) and not any(token in line for token in ALLOWED):
                violations.append(f"{path.relative_to(root)}:{line_number}: {stripped}")

    if violations:
        print("direct zig build entrypoints bypass the VJ build guard:", file=sys.stderr)
        print("\n".join(violations), file=sys.stderr)
        return 1
    print("VJ build entrypoint audit: PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

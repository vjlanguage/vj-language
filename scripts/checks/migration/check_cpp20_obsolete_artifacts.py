#!/usr/bin/env python3
"""Reject reintroduced obsolete C API tests and ABI snapshot artifacts."""

from __future__ import annotations

from pathlib import Path
import re
import sys


ROOT = Path(__file__).resolve().parents[3]
PATHS = (ROOT / "tests", ROOT / "build")
OBSOLETE_NAME = re.compile(
    r"(?:^|[-_])(c_api|c-api|abi_snapshot|abi-snapshot|c11_compat|c11-compat)"
    r"(?:[-_.]|$)",
    re.IGNORECASE,
)
OBSOLETE_REFERENCE = re.compile(
    r"\b(?:test_c_api|c_api_test|abi_snapshot|c11_compat)\b",
    re.IGNORECASE,
)


def iter_files() -> list[Path]:
    files: list[Path] = []
    for path_root in PATHS:
        if path_root.is_dir():
            files.extend(path for path in path_root.rglob("*") if path.is_file())
    files.append(ROOT / "Makefile")
    return sorted(set(files))


def main() -> int:
    path_hits: list[str] = []
    reference_hits: list[str] = []
    for path in iter_files():
        relative = path.relative_to(ROOT).as_posix()
        if OBSOLETE_NAME.search(path.name):
            path_hits.append(relative)
        if path.suffix in {".zig", ".cpp", ".hpp", ".h", ".c", ".sh", ""}:
            text = path.read_text(encoding="utf-8", errors="ignore")
            for line_number, line in enumerate(text.splitlines(), 1):
                if OBSOLETE_REFERENCE.search(line):
                    reference_hits.append(f"{relative}:{line_number}")

    print(f"obsolete_path_count={len(path_hits)}")
    print(f"obsolete_reference_count={len(reference_hits)}")
    for hit in path_hits:
        print(f"obsolete_path={hit}")
    for hit in reference_hits:
        print(f"obsolete_reference={hit}")
    if path_hits or reference_hits:
        print("status=FAILED")
        return 1
    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())

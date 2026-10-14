#!/usr/bin/env python3
"""Replace the Stage9 Chinese C++ root-cause phrase with English text."""

from __future__ import annotations

import argparse
import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]

REPLACEMENTS: tuple[tuple[str, str], ...] = (
    (
        "VJ Language C++ source-layer root cause",
        "VJ Language C++ source-layer root cause",
    ),
    (
        "C++ source-layer root cause",
        "C++ source-layer root cause",
    ),
)

TEXT_SUFFIXES: frozenset[str] = frozenset(
    {
        ".md",
        ".txt",
        ".py",
        ".sh",
        ".vj",
        ".cpp",
        ".cc",
        ".cxx",
        ".c",
        ".h",
        ".hpp",
        ".hh",
        ".zig",
        ".json",
        ".toml",
        ".yaml",
        ".yml",
    }
)

TEXT_FILENAMES: frozenset[str] = frozenset(
    {
        "Makefile",
        "AGENTS.md",
    }
)

SKIP_DIRS: frozenset[str] = frozenset(
    {
        ".git",
        ".codex/plugins",
        "zig-out",
        "zig-cache",
        "build",
        "dist",
        "__pycache__",
        "vendor",
        "third_party",
    }
)


def should_skip(path: Path) -> bool:
    return any(part in SKIP_DIRS for part in path.parts)


def is_text_candidate(path: Path) -> bool:
    return path.name in TEXT_FILENAMES or path.suffix in TEXT_SUFFIXES


def iter_candidates(root: Path) -> list[Path]:
    files: list[Path] = []
    for path in root.rglob("*"):
        if not path.is_file():
            continue
        if should_skip(path.relative_to(root)):
            continue
        if is_text_candidate(path):
            files.append(path)
    return sorted(files)


def apply_replacements(text: str) -> tuple[str, int]:
    updated = text
    replacements = 0
    for old, new in REPLACEMENTS:
        count = updated.count(old)
        if count == 0:
            continue
        updated = updated.replace(old, new)
        replacements += count
    return updated, replacements


def process_file(path: Path, write: bool) -> int:
    try:
        original = path.read_text(encoding="utf-8")
    except UnicodeDecodeError:
        return 0

    updated, replacements = apply_replacements(original)
    if replacements == 0:
        return 0

    rel = path.relative_to(ROOT)
    print(f"match file={rel} replacements={replacements}")
    if write:
        path.write_text(updated, encoding="utf-8")
    return replacements


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Replace the Stage9 Chinese C++ root-cause phrase with English text."
    )
    parser.add_argument(
        "--write",
        action="store_true",
        help="Write replacements in place. Without this flag the script runs as a dry-run.",
    )
    parser.add_argument(
        "--root",
        type=Path,
        default=ROOT,
        help="Repository root to scan. Defaults to the current project root.",
    )
    args = parser.parse_args()

    root = args.root.resolve()
    if not root.is_dir():
        print(f"error: root is not a directory: {root}")
        return 1

    changed_files = 0
    total_replacements = 0
    for path in iter_candidates(root):
        replacements = process_file(path, args.write)
        if replacements == 0:
            continue
        changed_files += 1
        total_replacements += replacements

    mode = "write" if args.write else "dry-run"
    print(
        f"status=OK mode={mode} changed_files={changed_files} total_replacements={total_replacements}"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())

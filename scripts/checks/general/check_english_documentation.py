#!/usr/bin/env python3
"""Reject CJK text in project-owned documentation files."""

from __future__ import annotations

import os
from pathlib import Path
import re
import sys


ROOT = Path(__file__).resolve().parents[3]
DOCUMENT_SUFFIXES = {
    ".adoc", ".html", ".md", ".mdx", ".org", ".pod", ".rst", ".tex", ".txt",
}
EXCLUDED_PARTS = {
    ".cache", ".git", ".venv", "build", "dist", "generated", "node_modules",
    "target", "third_party", "vendor", "zig-out", ".zig-cache", ".vj-cache",
    ".vj-run-cache", ".e2e", "coverage",
}
CJK = re.compile(r"[\u3400-\u4dbf\u4e00-\u9fff\uf900-\ufaff]")
FENCE = re.compile(r"^ {0,3}(`{3,}|~{3,})(.*)$")


def is_excluded_name(name: str) -> bool:
    return name in EXCLUDED_PARTS or name.startswith((".zig-cache-", ".vj-cache-"))


def documentation_files() -> list[Path]:
    documents = []
    for directory, subdirectories, filenames in os.walk(ROOT):
        subdirectories[:] = [name for name in subdirectories if not is_excluded_name(name)]
        relative_directory = Path(directory).relative_to(ROOT)
        if relative_directory.parts[:3] == ("docs", "plan", "evidence"):
            subdirectories.clear()
            continue
        for name in filenames:
            if is_excluded_name(name):
                continue
            path = Path(directory, name)
            if path.suffix.lower() in DOCUMENT_SUFFIXES and path.is_file():
                documents.append(path)
    return sorted(documents)


def non_english_prose_lines(text: str) -> list[int]:
    """Return prose lines with CJK text; fenced examples may contain literals."""
    violations = []
    fence_character = None
    fence_length = 0
    for line_number, line in enumerate(text.splitlines(), start=1):
        match = FENCE.match(line)
        if fence_character is not None:
            if match and match[1][0] == fence_character and len(match[1]) >= fence_length:
                fence_character = None
                fence_length = 0
            continue
        if match:
            fence_character = match[1][0]
            fence_length = len(match[1])
            continue
        if CJK.search(line):
            violations.append(line_number)
    return violations


def main() -> int:
    violations: list[str] = []
    scanned = 0
    for path in documentation_files():
        try:
            text = path.read_text(encoding="utf-8")
        except (OSError, UnicodeError) as error:
            violations.append(f"{path.relative_to(ROOT)}: cannot read as UTF-8: {error}")
            continue
        scanned += 1
        for line_number in non_english_prose_lines(text):
            violations.append(f"{path.relative_to(ROOT)}:{line_number}: documentation must be English")

    if violations:
        print("English documentation check failed:", file=sys.stderr)
        print("\n".join(violations), file=sys.stderr)
        return 1

    print(f"English documentation check passed ({scanned} files).")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

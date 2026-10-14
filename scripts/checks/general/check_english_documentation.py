#!/usr/bin/env python3
"""Reject CJK text in project-owned documentation files."""

from __future__ import annotations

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
    ".vj-run-cache",
}
CJK = re.compile(r"[\u3400-\u4dbf\u4e00-\u9fff\uf900-\ufaff]")


def is_generated_path(path: Path) -> bool:
    parts = path.relative_to(ROOT).parts
    return bool(EXCLUDED_PARTS.intersection(parts)) or any(
        part.startswith(".zig-cache-") or part.startswith(".vj-cache-")
        for part in parts
    )


def documentation_files() -> list[Path]:
    return sorted(
        path
        for path in ROOT.rglob("*")
        if path.is_file()
        and path.suffix.lower() in DOCUMENT_SUFFIXES
        and not is_generated_path(path)
    )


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
        for line_number, line in enumerate(text.splitlines(), start=1):
            if CJK.search(line):
                violations.append(
                    f"{path.relative_to(ROOT)}:{line_number}: documentation must be English"
                )

    if violations:
        print("English documentation check failed:", file=sys.stderr)
        print("\n".join(violations), file=sys.stderr)
        return 1

    print(f"English documentation check passed ({scanned} files).")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

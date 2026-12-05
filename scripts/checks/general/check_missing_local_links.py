#!/usr/bin/env python3
"""Require missing local Markdown links to be labeled unavailable."""

from pathlib import Path
import re
import subprocess
import sys
from urllib.parse import unquote


ROOT = Path(__file__).resolve().parents[3]
MARKER = "unavailable"
MARKER_WINDOW = 40
TEXT_SUFFIXES = {".adoc", ".md", ".mdc", ".mdx", ".org", ".pod", ".rst", ".tex"}
LINK = re.compile(r"\[[^]]*\]\(([^)]+)\)")


def tracked_text_files() -> list[Path]:
    output = subprocess.check_output(["git", "ls-files", "-z"], cwd=ROOT)
    files: list[Path] = []
    for raw_path in output.split(b"\0"):
        if not raw_path:
            continue
        relative = Path(raw_path.decode())
        if relative.suffix.lower() not in TEXT_SUFFIXES:
            continue
        if {"vendor", "third_party"} & set(relative.parts):
            continue
        if relative.parts[:3] in {
            ("docs", "plan", "evidence"),
            ("docs", "research", "evidence"),
        }:
            continue
        absolute = ROOT / relative
        if absolute.is_file():
            files.append(absolute)
    return files


def scan() -> tuple[int, int, list[str]]:
    checked = 0
    missing = 0
    failures: list[str] = []
    for path in tracked_text_files():
        try:
            lines = path.read_text(encoding="utf-8").splitlines()
        except UnicodeDecodeError:
            continue
        for line_number, line in enumerate(lines, start=1):
            for match in LINK.finditer(line):
                target = match.group(1).strip()
                if target.startswith(("http:", "https:", "mailto:", "#")):
                    continue
                target_path = unquote(target.split("#", 1)[0])
                if not target_path:
                    continue
                checked += 1
                if (path.parent / target_path).exists():
                    continue
                missing += 1
                suffix = line[match.end():match.end() + MARKER_WINDOW]
                if MARKER not in suffix.lower():
                    relative = path.relative_to(ROOT)
                    failures.append(f"{relative}:{line_number}: {target}")
    return checked, missing, failures


def main() -> int:
    checked, missing, failures = scan()
    if failures:
        print("Missing local links must be labeled unavailable:")
        for failure in failures:
            print(f"  {failure}")
        print(
            f"{len(failures)} unlabeled missing local links "
            f"({missing} missing, {checked} checked)"
        )
        return 1
    print(
        "Missing local link check passed "
        f"({checked} links checked; {missing} unavailable references labeled)."
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())

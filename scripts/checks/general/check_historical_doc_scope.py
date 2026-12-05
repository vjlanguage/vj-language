#!/usr/bin/env python3
"""Reject the superseded repeated banner in historical documentation."""

from __future__ import annotations

from pathlib import Path
import re
import sys

from check_english_documentation import documentation_files


ROOT = Path(__file__).resolve().parents[3]
HISTORICAL_MARKER = "VJ-DOC-SCOPE: historical"
OBSOLETE_NAVIGATION_TEXT = (
    "> Use the [accepted product direction]",
)
OBSOLETE_SCOPE_TEXT = (
    "> **Applicability:** Historical reference. The retained body describes an earlier",
    "[current source-state reference]",
)
ACTIVE_STATUS = re.compile(r"^\s*(?:>\s*)?Status:\s*(?:active|current)\b", re.IGNORECASE)
ACTIVE_APPLICABILITY = re.compile(
    r"^\s*>\s*\*\*Applicability:\*\*\s*Current\b", re.IGNORECASE
)


def scope_violations(text: str) -> list[str]:
    lines = text.splitlines()
    violations = []
    if any(all(fragment in line for fragment in OBSOLETE_NAVIGATION_TEXT) for line in lines):
        violations.append("obsolete product-direction navigation banner")
    marker = next(
        (index for index, line in enumerate(lines) if HISTORICAL_MARKER in line),
        None,
    )
    if marker is None:
        return violations
    header = []
    for line in lines[marker + 1 :]:
        if line.startswith("## "):
            break
        header.append(line)
    if any(
        ACTIVE_STATUS.search(line) or ACTIVE_APPLICABILITY.search(line)
        for line in header
    ):
        violations.append("historical scope contradicts active status")
    notice = []
    for line in lines[marker + 1 :]:
        if not line.startswith("> "):
            break
        notice.append(line)
    if any(fragment in "\n".join(notice) for fragment in OBSOLETE_SCOPE_TEXT):
        violations.append("historical scope repeats obsolete guidance")
    return violations


def main() -> int:
    violations: list[str] = []
    for path in documentation_files():
        try:
            text = path.read_text(encoding="utf-8")
        except (OSError, UnicodeError) as error:
            violations.append(f"{path.relative_to(ROOT)}: cannot read as UTF-8: {error}")
            continue
        for violation in scope_violations(text):
            violations.append(f"{path.relative_to(ROOT)}: {violation}")

    if violations:
        print("historical documentation scope check failed:", file=sys.stderr)
        print("\n".join(violations), file=sys.stderr)
        return 1

    print("historical documentation scope check passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

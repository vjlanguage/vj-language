#!/usr/bin/env python3
"""
Lock the top-level GA tutorial entrypoints to camelCase helper names.
"""

from __future__ import annotations

from pathlib import Path
import re
import sys


FUNC_PATTERN = re.compile(r"\b(?:export\s+)?func\s+([A-Za-z][A-Za-z0-9_]*)\b")

TUTORIAL_FILES: tuple[str, ...] = (
    "examples/tutorial/05Functions.vj",
    "examples/tutorial/08EnumsDemo.vj",
    "examples/tutorial/08EnumsMatch.vj",
    "examples/tutorial/08EnumsSimple.vj",
    "examples/tutorial/09ErrorHandling.vj",
)

def scan_file(path: Path) -> list[str]:
    text = path.read_text(encoding="utf-8", errors="ignore")
    return [match.group(1) for match in FUNC_PATTERN.finditer(text) if "_" in match.group(1)]


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    failures: list[str] = []

    for relative_path in TUTORIAL_FILES:
        path = repo_root / relative_path
        snake_funcs = scan_file(path)
        print(
            "actual_file="
            f"{relative_path}|snake_funcs={len(snake_funcs)}|names={','.join(snake_funcs)}"
        )
        if snake_funcs:
            failures.append(
                f"GA tutorial example still exports snake_case callable names: {relative_path} -> {snake_funcs}"
            )

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())

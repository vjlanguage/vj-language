#!/usr/bin/env python3
"""Reject legacy recursive-descent or hybrid parser edges in active code."""

from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[3]
ACTIVE_ROOTS = (ROOT / "src", ROOT / "include", ROOT / "tests", ROOT / "benchmarks")
ACTIVE_FILES = (ROOT / "build.zig", ROOT / "Makefile")
FORBIDDEN = (
    "PARSER_RECURSIVE_DESCENT",
    "PARSER_HYBRID",
    "HybridParser",
    "hybrid_parser",
    "VJ_PARSER_COMPARE",
    '"vj/parser.h"',
    '"vj/statement.h"',
    '"vj/expression.h"',
    r"(?<![A-Za-z_])parser_init\(",
    r"(?<![A-Za-z_])parser_parse\(",
    r"(?<![A-Za-z_])parser_create\(",
    r"(?<![A-Za-z_])parser_destroy\(",
    r"(?<![A-Za-z_])parser_had_error\(",
    r"(?<![A-Za-z_])parser_error_count\(",
    r"(?<![A-Za-z_])parser_get_error\(",
    r"(?<![A-Za-z_])decl_parse\(",
    r"(?<![A-Za-z_])vj_parser_init\(",
    r"(?<![A-Za-z_])vj_parser_parse\(",
    r"(?<![A-Za-z_])vj_parser_destroy\(",
    r"(?<![A-Za-z_])VjParser(?![A-Za-z_])",
    r"(?<![A-Za-z_])VjAST(?![A-Za-z_])",
)
FORBIDDEN_FILES = {
    "parser.cpp",
    "expression.cpp",
    "statement.cpp",
    "hybrid_parser.cpp",
    "hybrid_parser.h",
    "parser.hpp",
    "test_llstar_vs_recursive.cpp",
}


def files_to_check():
    for root in ACTIVE_ROOTS:
        if not root.exists():
            continue
        for path in root.rglob("*"):
            if path.is_file() and ".codegraph" not in path.parts and "vendor" not in path.parts and "third_party" not in path.parts:
                yield path
    yield from ACTIVE_FILES


def main() -> int:
    failures = []
    for path in files_to_check():
        if path.name in FORBIDDEN_FILES:
            failures.append(f"legacy parser file remains: {path.relative_to(ROOT)}")
            continue
        try:
            text = path.read_text(encoding="utf-8")
        except (UnicodeDecodeError, OSError):
            continue
        for needle in FORBIDDEN:
            matched = re.search(needle, text) if needle.startswith("(?<") else needle in text
            if matched:
                failures.append(f"{path.relative_to(ROOT)} contains {needle}")
    if failures:
        print("VJ LL(*)-only migration gate: FAILED")
        print("\n".join(f"- {failure}" for failure in sorted(set(failures))))
        return 1
    print("VJ LL(*)-only migration gate: PASSED")
    return 0


if __name__ == "__main__":
    sys.exit(main())

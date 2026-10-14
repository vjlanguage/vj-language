#!/usr/bin/env python3
"""Check the project-owned C++20 source policy.

The migration is intentionally staged:

* default mode reports the current residue inventory and exits successfully;
* ``--strict`` fails while project-owned ``.c``/``.h`` or ``extern "C"``
  remains, and becomes the final B10 repository gate.

Vendor and third-party trees are not scanned. System headers are also not
scanned because they are include dependencies, not project-owned source files.
"""

from __future__ import annotations

import argparse
from pathlib import Path
import re
import sys


PROJECT_ROOTS = (Path("include"), Path("src"))
EXCLUDED_PARTS = {"vendor", "third_party", ".git", "zig-out", ".zig-cache"}
PROJECT_SOURCE_SUFFIXES = {".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp"}
EXTERN_C_PATTERN = re.compile(r'extern\s+"C"')
COMMENT_PATTERN = re.compile(r'//[^\n]*|/\*.*?\*/', re.DOTALL)
INCLUDE_PATTERN = re.compile(r'#\s*include\s*[<"]([^">]+)[">]')
C_STANDARD_HEADERS = {
    "assert.h",
    "complex.h",
    "ctype.h",
    "errno.h",
    "fenv.h",
    "float.h",
    "inttypes.h",
    "iso646.h",
    "limits.h",
    "locale.h",
    "math.h",
    "setjmp.h",
    "signal.h",
    "stdalign.h",
    "stdarg.h",
    "stdbool.h",
    "stddef.h",
    "stdint.h",
    "stdio.h",
    "stdlib.h",
    "stdnoreturn.h",
    "string.h",
    "tgmath.h",
    "time.h",
    "uchar.h",
    "wchar.h",
    "wctype.h",
}


def is_project_file(path: Path) -> bool:
    return not bool(set(path.parts) & EXCLUDED_PARTS)


def iter_project_files(repo_root: Path) -> list[Path]:
    files: list[Path] = []
    for root in PROJECT_ROOTS:
        absolute_root = repo_root / root
        if not absolute_root.is_dir():
            continue
        files.extend(
            path
            for path in absolute_root.rglob("*")
            if path.is_file()
            and path.suffix in PROJECT_SOURCE_SUFFIXES
            and is_project_file(path.relative_to(repo_root))
        )
    return sorted(files)


def scan(repo_root: Path) -> tuple[list[str], list[str], list[str]]:
    forbidden_extensions: list[str] = []
    extern_c_files: list[str] = []
    c_standard_header_includes: list[str] = []

    for path in iter_project_files(repo_root):
        relative = path.relative_to(repo_root).as_posix()
        if path.suffix in {".c", ".h", ".hh"}:
            forbidden_extensions.append(relative)
        text = path.read_text(encoding="utf-8", errors="ignore")
        code = COMMENT_PATTERN.sub("", text)
        if EXTERN_C_PATTERN.search(code):
            extern_c_files.append(relative)
        if path.suffix in {".cc", ".cpp", ".cxx", ".hpp"}:
            for match in INCLUDE_PATTERN.finditer(text):
                if match.group(1) in C_STANDARD_HEADERS:
                    c_standard_header_includes.append(
                        f"{relative}:{match.group(1)}"
                    )

    return forbidden_extensions, extern_c_files, c_standard_header_includes


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--strict",
        action="store_true",
        help="fail when any project-owned C extension or C linkage remains",
    )
    args = parser.parse_args()

    repo_root = Path(__file__).resolve().parents[3]
    forbidden_extensions, extern_c_files, c_standard_header_includes = scan(repo_root)

    print(f"project_root_count={len(PROJECT_ROOTS)}")
    print(f"project_source_count={len(iter_project_files(repo_root))}")
    print(f"forbidden_c_extension_count={len(forbidden_extensions)}")
    print(f"extern_c_file_count={len(extern_c_files)}")
    print(f"c_standard_header_include_count={len(c_standard_header_includes)}")

    for path in forbidden_extensions:
        print(f"forbidden_c_extension={path}")
    for path in extern_c_files:
        print(f"extern_c_file={path}")
    for include in c_standard_header_includes:
        print(f"c_standard_header_include={include}")

    if args.strict and (
        forbidden_extensions or extern_c_files or c_standard_header_includes
    ):
        print("status=FAILED")
        return 1

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())

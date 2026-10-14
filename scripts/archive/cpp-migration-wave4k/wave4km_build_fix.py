#!/usr/bin/env python3
"""Wave 4km: update build.zig for C++ test harness."""

from __future__ import annotations

import re
from pathlib import Path

BUILD = Path(__file__).resolve().parents[1] / "build.zig"

BLOCK_RE = re.compile(
    r"(?P<indent>\s*)(?P<exe>\w+)\.addCSourceFiles\(\.\{\s*"
    r"\.files = &\.\{(?P<files>[^}]*)\},\s*"
    r"\.flags = (?P<flags>c_flags|getPlatformFlags\(target\.result\)),\s*\}\);",
    re.S,
)


def parse_files(body: str) -> list[str]:
    out: list[str] = []
    for line in body.splitlines():
        line = line.strip()
        if not line or line.startswith("//"):
            continue
        m = re.match(r'"(?P<path>[^"]+)"', line.rstrip(","))
        if m:
            out.append(m.group("path"))
    return out


def format_files(files: list[str], indent: str) -> str:
    inner = f"{indent}    "
    return "\n".join(f'{inner}"{f}",' for f in files)


def main() -> None:
    text = BUILD.read_text()

    # tests/*.c -> tests/*.cpp
    text = re.sub(r'"tests/([^"]+)\.c"', r'"tests/\1.cpp"', text)
    text = re.sub(
        r'b\.path\("tests/([^"]+)\.c"\)',
        r'b.path("tests/\1.cpp")',
        text,
    )

    # Drop C branches for migrated optional test paths
    text = re.sub(
        r"if \(use_cpp_generics_tests\) \{\s*"
        r"(\w+)\.addCSourceFile\(\.\{\s*"
        r'\.file = b\.path\("tests/unit/test_generics\.cpp"\),\s*'
        r"\.flags = cpp_flags,\s*\}\);\s*"
        r'\1\.linkSystemLibrary\("c\+\+"\);\s*'
        r"\}else \{\s*"
        r"\1\.addCSourceFile\(\.\{\s*"
        r'\.file = b\.path\("tests/unit/test_generics\.c"\),\s*'
        r"\.flags = c_flags,\s*\}\);\s*"
        r"\}",
        r'\1.addCSourceFile(.{ .file = b.path("tests/unit/test_generics.cpp"), .flags = cpp_flags });\n    \1.linkSystemLibrary("c++");',
        text,
        flags=re.S,
    )
    text = re.sub(
        r"if \(use_cpp_generics_tests\) \{\s*"
        r"(\w+)\.addCSourceFile\(\.\{\s*"
        r'\.file = b\.path\("tests/unit/test_generics_semantic\.cpp"\),\s*'
        r"\.flags = cpp_flags,\s*\}\);\s*"
        r'\1\.linkSystemLibrary\("c\+\+"\);\s*'
        r"\}else \{\s*"
        r"\1\.addCSourceFile\(\.\{\s*"
        r'\.file = b\.path\("tests/unit/test_generics_semantic\.c"\),\s*'
        r"\.flags = c_flags,\s*\}\);\s*"
        r"\}",
        r'\1.addCSourceFile(.{ .file = b.path("tests/unit/test_generics_semantic.cpp"), .flags = cpp_flags });\n    \1.linkSystemLibrary("c++");',
        text,
        flags=re.S,
    )
    text = re.sub(
        r"if \(use_cpp_generics_tests\) \{\s*"
        r"(\w+)\.addCSourceFile\(\.\{\s*"
        r'\.file = b\.path\("tests/unit/test_monomorph\.cpp"\),\s*'
        r"\.flags = cpp_flags,\s*\}\);\s*"
        r'\1\.linkSystemLibrary\("c\+\+"\);\s*'
        r"\}else \{\s*"
        r"\1\.addCSourceFile\(\.\{\s*"
        r'\.file = b\.path\("tests/unit/test_monomorph\.c"\),\s*'
        r"\.flags = c_flags,\s*\}\);\s*"
        r"\}",
        r'\1.addCSourceFile(.{ .file = b.path("tests/unit/test_monomorph.cpp"), .flags = cpp_flags });\n    \1.linkSystemLibrary("c++");',
        text,
        flags=re.S,
    )
    text = re.sub(
        r"if \(use_cpp_xxhash_test\) \{\s*"
        r"(\w+)\.addCSourceFile\(\.\{\s*"
        r'\.file = b\.path\("tests/unit/test_xxhash\.cpp"\),\s*'
        r"\.flags = cpp_flags,\s*\}\);\s*"
        r'\1\.linkSystemLibrary\("c\+\+"\);\s*'
        r"\}else \{\s*"
        r"\1\.addCSourceFile\(\.\{\s*"
        r'\.file = b\.path\("tests/unit/test_xxhash\.c"\),\s*'
        r"\.flags = c_flags,\s*\}\);\s*"
        r"\}",
        r'\1.addCSourceFile(.{ .file = b.path("tests/unit/test_xxhash.cpp"), .flags = cpp_flags });\n        \1.linkSystemLibrary("c++");',
        text,
        flags=re.S,
    )

    changed = 0

    def repl(m: re.Match[str]) -> str:
        nonlocal changed
        indent = m.group("indent")
        exe = m.group("exe")
        files = parse_files(m.group("files"))
        if not files:
            return m.group(0)
        if not all(f.startswith("tests/") and f.endswith(".cpp") for f in files):
            return m.group(0)
        changed += 1
        after = text[m.end() : m.end() + 800]
        parts = [
            f"{indent}{exe}.addCSourceFiles(.{{\n"
            f"{indent}    .files = &.{{\n"
            f"{format_files(files, indent)}\n"
            f"{indent}    }},\n"
            f"{indent}    .flags = cpp_flags,\n"
            f"{indent}}});",
        ]
        if f'{exe}.linkSystemLibrary("c++")' not in after:
            parts.append(f'{indent}{exe}.linkSystemLibrary("c++");')
        return "\n".join(parts)

    text = BLOCK_RE.sub(repl, text)
    BUILD.write_text(text)
    print(f"upgraded {changed} test-only blocks to cpp_flags")


if __name__ == "__main__":
    main()

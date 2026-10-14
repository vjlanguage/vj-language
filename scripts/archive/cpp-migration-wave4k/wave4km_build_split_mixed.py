#!/usr/bin/env python3
"""Split mixed vendor C + test C++ blocks using getPlatformFlags."""

from __future__ import annotations

import re
from pathlib import Path

BUILD = Path(__file__).resolve().parents[1] / "build.zig"

BLOCK_RE = re.compile(
    r"(?P<indent>\s*)(?P<exe>\w+)\.addCSourceFiles\(\.\{\s*"
    r"\.files = &\.\{(?P<files>[^}]*)\},\s*"
    r"\.flags = getPlatformFlags\(target\.result\),\s*\n\s*\}\);",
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


def fmt(files: list[str], indent: str) -> str:
    inner = f"{indent}    "
    return "\n".join(f'{inner}"{f}",' for f in files)


def main() -> None:
    text = BUILD.read_text()
    changed = 0

    def repl(m: re.Match[str]) -> str:
        nonlocal changed
        indent = m.group("indent")
        exe = m.group("exe")
        files = parse_files(m.group("files"))
        c_files = [f for f in files if f.endswith(".c")]
        cpp_files = [f for f in files if f.endswith(".cpp")]
        if not c_files or not cpp_files:
            return m.group(0)
        changed += 1
        after = text[m.end() : m.end() + 800]
        parts = [
            f"{indent}{exe}.addCSourceFiles(.{{\n"
            f"{indent}    .files = &.{{\n{fmt(c_files, indent)}\n{indent}    }},\n"
            f"{indent}    .flags = c_flags,\n{indent}}});",
        ]
        parts.append(
            f"{indent}{exe}.addCSourceFiles(.{{\n"
            f"{indent}    .files = &.{{\n{fmt(cpp_files, indent)}\n{indent}    }},\n"
            f"{indent}    .flags = cpp_flags,\n{indent}}});"
        )
        if f'{exe}.linkSystemLibrary("c++")' not in after:
            parts.append(f'{indent}{exe}.linkSystemLibrary("c++");')
        return "\n".join(parts)

    BUILD.write_text(BLOCK_RE.sub(repl, text))
    print(f"split {changed} mixed getPlatformFlags blocks")


if __name__ == "__main__":
    main()

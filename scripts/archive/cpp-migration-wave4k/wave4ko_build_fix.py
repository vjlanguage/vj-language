#!/usr/bin/env python3
"""Wave 4ko: update build.zig for C++ tools."""

from __future__ import annotations

import re
from pathlib import Path

BUILD = Path(__file__).resolve().parents[1] / "build.zig"

BLOCK_RE = re.compile(
    r"(?P<indent>\s*)(?P<exe>\w+)\.addCSourceFiles\(\.\{\s*"
    r"\.files = &\.\{(?P<files>[^}]*)\},\s*"
    r"\.flags = (?P<flags>c_flags|getPlatformFlags\(target\.result\)|&\.\{[^}]+\}),\s*\}\);",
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


def upgrade_tool_only_blocks(text: str) -> str:
    def repl(m: re.Match[str]) -> str:
        files = parse_files(m.group("files"))
        if not files or not all(
            f.startswith("tools/") and f.endswith(".cpp") for f in files
        ):
            return m.group(0)
        indent = m.group("indent")
        exe = m.group("exe")
        files_block = format_files(files, indent)
        return (
            f"{indent}{exe}.addCSourceFiles(.{{\n"
            f"{indent}    .files = &.{{\n{files_block}\n{indent}    }},\n"
            f"{indent}    .flags = cpp_flags,\n{indent}}});\n"
            f'{indent}{exe}.linkSystemLibrary("c++");'
        )

    return BLOCK_RE.sub(repl, text)


def main() -> None:
    text = BUILD.read_text()
    text = re.sub(r'"tools/([^"]+)\.c"', r'"tools/\1.cpp"', text)
    text = re.sub(
        r'b\.path\("tools/([^"]+)\.c"\)',
        r'b.path("tools/\1.cpp")',
        text,
    )
    text = upgrade_tool_only_blocks(text)
    BUILD.write_text(text)
    print("Updated build.zig for Wave 4ko")


if __name__ == "__main__":
    main()

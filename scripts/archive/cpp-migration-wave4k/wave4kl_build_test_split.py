#!/usr/bin/env python3
"""Split mixed C test + C++ source blocks in build.zig."""

from __future__ import annotations

import re
from pathlib import Path

BUILD = Path(__file__).resolve().parents[1] / "build.zig"

CPP_HELPERS: dict[str, tuple[str, str]] = {
    "src/utils/profiler.cpp": ("addCompilerCoreProfiler", "b, {exe}, cpp_flags"),
    "src/module/module.cpp": ("addCompilerCoreModule", "b, {exe}, cpp_flags"),
    "src/platform/platform.cpp": ("addCompilerCorePlatform", "b, {exe}, cpp_flags"),
    "src/build/build.cpp": ("addCompilerCoreBuildSystem", "b, {exe}, cpp_flags"),
}

BLOCK_RE = re.compile(
    r"(?P<indent>\s*)(?P<exe>\w+)\.addCSourceFiles\(\.\{\s*"
    r"\.files = &\.\{(?P<files>[^}]*)\},\s*"
    r"\.flags = cpp_flags,\s*\}\);",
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
    lines = [f'{inner}"{f}",' for f in files]
    return "\n".join(lines)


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
        if not c_files:
            return m.group(0)

        changed += 1
        after = text[m.end() : m.end() + 4000]

        parts: list[str] = []
        parts.append(
            f"{indent}{exe}.addCSourceFiles(.{{\n"
            f"{indent}    .files = &.{{\n"
            f"{format_files(c_files, indent)}\n"
            f"{indent}    }},\n"
            f"{indent}    .flags = c_flags,\n"
            f"{indent}}});"
        )

        for cpp in cpp_files:
            helper = CPP_HELPERS.get(cpp)
            if helper:
                fn, args = helper
                call = f"{indent}{fn}({args.format(exe=exe)});"
                if call not in after:
                    parts.append(call)
            else:
                parts.append(
                    f'{indent}{exe}.addCSourceFile(.{{ .file = b.path("{cpp}"), .flags = cpp_flags }});'
                )

        if cpp_files and f'{exe}.linkSystemLibrary("c++")' not in after[:800]:
            parts.append(f'{indent}{exe}.linkSystemLibrary("c++");')

        return "\n".join(parts)

    new_text = BLOCK_RE.sub(repl, text)
    if changed:
        BUILD.write_text(new_text)
    print(f"split {changed} mixed test/cpp blocks")


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Strip runtime extended .cpp from c_flags blocks; inject addCompilerCoreRuntimeExtended."""

from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build.zig"

RUNTIME_EXT = re.compile(
    r'^\s+"(src/runtime/(?:gen_gc|runtime_ds|io|hot_reload)\.(?:c|cpp))",\s*$\n',
    re.MULTILINE,
)

C_SOURCES_BLOCK = re.compile(
    r"(\w+\.addCSourceFiles\(\.\{\s*\.files = &\.\{[\s\S]*?\},\s*"
    r"\.flags = getPlatformFlags\([^)]+\),\s*\}\);)",
    re.MULTILINE,
)

TARGETS = [
    "test_hot_reload_exe",
    "test_repl_exe",
]


def strip_block(block: str) -> tuple[str, int]:
    n = 0

    def repl(_: re.Match[str]) -> str:
        nonlocal n
        n += 1
        return ""

    return RUNTIME_EXT.sub(repl, block), n


def strip_from_c_blocks(text: str) -> tuple[str, int]:
    total = 0

    def repl(m: re.Match[str]) -> str:
        nonlocal total
        block, n = strip_block(m.group(1))
        total += n
        return block

    return C_SOURCES_BLOCK.sub(repl, text), total


def inject_extended(text: str) -> str:
    for exe in TARGETS:
        marker = f"addCompilerCoreRuntimeExtended(b, {exe}"
        if marker in text:
            continue
        m = re.search(
            rf"({re.escape(exe)}\.addCSourceFiles\(\.\{{[\s\S]*?\}}\);\n)",
            text,
        )
        if not m:
            continue
        insert = f"    addCompilerCoreRuntimeExtended(b, {exe}, cpp_flags);\n"
        text = text.replace(m.group(1), m.group(1) + insert, 1)
        print(f"  injected RuntimeExtended for {exe}")
    return text


def main() -> None:
    text = BUILD.read_text()
    text, n = strip_from_c_blocks(text)
    print(f"  stripped {n} runtime extended paths from c_flags blocks")
    text = inject_extended(text)
    BUILD.write_text(text)
    print("Done")


if __name__ == "__main__":
    main()

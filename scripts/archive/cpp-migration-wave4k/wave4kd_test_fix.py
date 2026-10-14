#!/usr/bin/env python3
"""Strip runtime base .cpp from c_flags blocks; inject addCompilerCoreRuntimeBase."""

from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build.zig"

RUNTIME_BASE_CPP = re.compile(
    r'^\s+"(src/runtime/(?:memory|gc|ffi|exceptions|runtime|allocator)\.cpp)",\s*$\n',
    re.MULTILINE,
)

RUNTIME_BASE_C = re.compile(
    r'^\s+"(src/runtime/(?:memory|gc|ffi|exceptions|runtime|allocator)\.c)",\s*$\n',
    re.MULTILINE,
)

C_SOURCES_BLOCK = re.compile(
    r"(\w+\.addCSourceFiles\(\.\{\s*\.files = &\.\{[\s\S]*?\},\s*"
    r"\.flags = getPlatformFlags\([^)]+\),\s*\}\);)",
    re.MULTILINE,
)

# Exes that reference runtime base sources in their c_flags file list.
TARGETS = [
    "testExceptions_exe",
    "testException_propagation_exe",
    "test_finally_execution_exe",
    "testException_in_handlers_exe",
    "test_ffi_exe",
    "test_vm_exe",
    "test_vm_debug_exe",
    "test_closure_exe",
    "test_hot_reload_exe",
    "test_jit_exe",
    "test_jit_advanced_exe",
    "test_compile_opt_exe",
    "test_repl_exe",
    "jit_bench_exe",
]


def strip_runtime_from_c_blocks(text: str) -> tuple[str, int]:
    total = 0

    def strip_block(block: str) -> tuple[str, int]:
        n = 0

        def repl(_: re.Match[str]) -> str:
            nonlocal n
            n += 1
            return ""

        return RUNTIME_BASE_CPP.sub(repl, RUNTIME_BASE_C.sub(repl, block)), n

    def repl(m: re.Match[str]) -> str:
        nonlocal total
        block, n = strip_block(m.group(1))
        total += n
        return block

    text = C_SOURCES_BLOCK.sub(repl, text)
    return text, total


def inject_runtime_base(text: str) -> str:
    for exe in TARGETS:
        marker = f"addCompilerCoreRuntimeBase(b, {exe}"
        if marker in text:
            continue
        m = re.search(
            rf"({re.escape(exe)}\.addCSourceFiles\(\.\{{[\s\S]*?\}}\);\n)",
            text,
        )
        if not m:
            continue
        insert = f"    addCompilerCoreRuntimeBase(b, {exe}, cpp_flags);\n"
        text = text.replace(m.group(1), m.group(1) + insert, 1)
        print(f"  injected RuntimeBase for {exe}")
    return text


def main() -> None:
    text = BUILD.read_text()
    text, n = strip_runtime_from_c_blocks(text)
    print(f"  stripped {n} runtime base paths from c_flags blocks")
    text = inject_runtime_base(text)
    BUILD.write_text(text)
    print("Done")


if __name__ == "__main__":
    main()

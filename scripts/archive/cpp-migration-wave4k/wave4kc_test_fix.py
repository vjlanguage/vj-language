#!/usr/bin/env python3
"""Strip VM main/JIT .cpp from c_flags blocks; inject addCompilerCoreVmMain/Jit helpers."""

from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build.zig"

VM_MAIN_JIT_CPP = re.compile(
    r'^\s+"(src/vm/(?:vm|interpreter|fast_interp|jit|tier_manager|jit_optimized|'
    r"speculation|osr|deopt|compile_opt)\.cpp)\",\s*$\n",
    re.MULTILINE,
)

C_SOURCES_BLOCK = re.compile(
    r"(\w+\.addCSourceFiles\(\.\{\s*\.files = &\.\{[\s\S]*?\},\s*"
    r"\.flags = getPlatformFlags\([^)]+\),\s*\}\);)",
    re.MULTILINE,
)

TARGETS: dict[str, tuple[bool, bool, bool, bool]] = {
    # exe -> (needs_main, include_fast_interp, needs_jit, jit_include_compile_opt)
    "testExceptions_exe": (True, False, False, False),
    "testException_propagation_exe": (True, False, False, False),
    "test_finally_execution_exe": (True, False, False, False),
    "testException_in_handlers_exe": (True, False, False, False),
    "test_ffi_exe": (True, False, False, False),
    "test_vm_exe": (True, False, False, False),
    "test_vm_debug_exe": (True, False, False, False),
    "test_closure_exe": (True, False, False, False),
    "test_hot_reload_exe": (True, False, False, False),
    "test_jit_exe": (True, False, True, False),
    "test_jit_advanced_exe": (True, False, True, False),
    "test_compile_opt_exe": (True, False, True, True),
    "test_repl_exe": (True, True, True, True),
    "jit_bench_exe": (True, False, True, True),
}


def strip_block(block: str) -> tuple[str, int]:
    removed = 0

    def repl(m: re.Match[str]) -> str:
        nonlocal removed
        removed += 1
        return ""

    return VM_MAIN_JIT_CPP.sub(repl, block), removed


def strip_vm_cpp_from_c_blocks(text: str) -> tuple[str, int]:
    total = 0

    def repl(m: re.Match[str]) -> str:
        nonlocal total
        block, n = strip_block(m.group(1))
        total += n
        return block

    text = C_SOURCES_BLOCK.sub(repl, text)
    return text, total


def inject_vm_helpers(text: str) -> str:
    for exe, (needs_main, fast_interp, needs_jit, jit_compile_opt) in TARGETS.items():
        marker_main = f"addCompilerCoreVmMain(b, {exe}"
        if marker_main in text:
            continue

        m = re.search(
            rf"({re.escape(exe)}\.addCSourceFiles\(\.\{{[\s\S]*?\}}\);\n)",
            text,
        )
        if not m:
            print(f"  skip {exe}: addCSourceFiles block not found")
            continue

        insert = ""
        if needs_main:
            insert += (
                f"    addCompilerCoreVmMain(b, {exe}, cpp_flags, "
                f"{'true' if fast_interp else 'false'});\n"
            )
        if needs_jit:
            insert += (
                f"    addCompilerCoreVmJit(b, {exe}, cpp_flags, "
                f"{'true' if jit_compile_opt else 'false'});\n"
            )
        if not insert:
            continue

        text = text.replace(m.group(1), m.group(1) + insert, 1)
        print(f"  injected Vm helpers for {exe}")

    return text


def main() -> None:
    text = BUILD.read_text()
    text, n = strip_vm_cpp_from_c_blocks(text)
    print(f"  stripped {n} vm main/jit .cpp paths from c_flags blocks")
    text = inject_vm_helpers(text)
    BUILD.write_text(text)
    print("Done")


if __name__ == "__main__":
    main()

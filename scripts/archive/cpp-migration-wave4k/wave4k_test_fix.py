#!/usr/bin/env python3
"""Add addCompilerCoreVmStdlib helper and fix test targets mixing .cpp with c_flags."""

from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build.zig"

VM_CPP_IN_C_BLOCK = re.compile(
    r'^\s+"(src/vm/(?:vm_stdlib_\w+|value|stack|callframe|shape)\.cpp)",\s*$',
    re.MULTILINE,
)

STDLIB_HELPER = '''
fn addCompilerCoreVmStdlib(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
) void {
    const modules = [_][]const u8{
        "math", "string", "array", "time", "json", "io", "dispatch", "regex",
        "fs", "net", "db", "collections", "crypto",
    };
    for (modules) |mod| {
        const path = b.fmt("src/vm/vm_stdlib_{s}.cpp", .{mod});
        exe.addCSourceFile(.{ .file = b.path(path), .flags = cpp_flags });
    }
    exe.linkSystemLibrary("c++");
}

'''


def insert_stdlib_helper(text: str) -> str:
    marker = "fn addCompilerCoreVmCore("
    if "fn addCompilerCoreVmStdlib(" in text:
        return text
    idx = text.find(marker)
    if idx == -1:
        raise SystemExit("addCompilerCoreVmCore not found")
    return text[:idx] + STDLIB_HELPER + text[idx:]


def strip_cpp_from_c_blocks(text: str) -> tuple[str, int]:
    removed = 0

    def repl(m: re.Match[str]) -> str:
        nonlocal removed
        removed += 1
        return ""

    text = VM_CPP_IN_C_BLOCK.sub(repl, text)
    return text, removed


def inject_helpers_after_add_c_sources(text: str) -> str:
    """After test targets' addCSourceFiles, inject vm helpers if they reference vm.c."""
    targets = [
        "testExceptions_exe",
        "testException_propagation_exe",
        "test_finally_execution_exe",
        "testException_in_handlers_exe",
        "test_ffi_exe",
        "test_vm_exe",
        "test_vm_debug_exe",
        "test_jit_exe",
        "test_repl_exe",
    ]
    for exe in targets:
        needle = f"{exe}.addCSourceFiles"
        if f"addCompilerCoreVmCore(b, {exe}" in text:
            continue
        # find block end: next line starting with "    addCompilerCore" or "    test_" linkLibC
        m = re.search(
            rf"({re.escape(exe)}\.addCSourceFiles\(\{{[\s\S]*?\}}\);\n)",
            text,
        )
        if not m:
            continue
        block = m.group(1)
        if "src/vm/vm.c" not in block and exe not in (
            "test_vm_exe",
            "test_vm_debug_exe",
            "test_jit_exe",
            "testExceptions_exe",
            "test_ffi_exe",
            "test_repl_exe",
        ):
            continue
        insert = (
            f"    addCompilerCoreVmCore(b, {exe}, cpp_flags, true);\n"
            f"    addCompilerCoreVmStdlib(b, {exe}, cpp_flags);\n"
        )
        text = text.replace(block, block + insert, 1)
        print(f"  injected helpers for {exe}")
    # slim tests with partial vm
    slim = {
        "test_stdlib_exe": ("addCompilerCoreVmCore(b, test_stdlib_exe, cpp_flags, false);", False),
        "test_collections_exe": ("addCompilerCoreVmCore(b, test_collections_exe, cpp_flags, false);", False),
        "test_regex_exe": ("addCompilerCoreVmCore(b, test_regex_exe, cpp_flags, false);", False),
        "test_concurrency_exe": ("addCompilerCoreVmCore(b, test_concurrency_exe, cpp_flags, false);", False),
    }
    for exe, (line, stdlib) in slim.items():
        if line.split("(")[0] in text:
            continue
        m = re.search(rf"({exe}\.addCSourceFiles\(\{{[\s\S]*?\}}\);\n)", text)
        if not m:
            continue
        extra = f"    {line}\n"
        if stdlib:
            extra += f"    addCompilerCoreVmStdlib(b, {exe}, cpp_flags);\n"
        text = text.replace(m.group(1), m.group(1) + extra, 1)
        print(f"  injected slim helper for {exe}")
    return text


def main() -> None:
    text = BUILD.read_text()
    text = insert_stdlib_helper(text)
    text, n = strip_cpp_from_c_blocks(text)
    print(f"  stripped {n} vm .cpp paths from c_flags blocks")
    text = inject_helpers_after_add_c_sources(text)
    BUILD.write_text(text)
    print("Done")


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Wave 4ka: remove vm_stdlib .c twins — always use existing .cpp implementations."""

from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build.zig"
VM = ROOT / "src" / "vm"

STDLIB_MODULES = [
    "math",
    "string",
    "array",
    "time",
    "json",
    "io",
    "dispatch",
    "regex",
    "fs",
    "net",
    "db",
    "collections",
    "crypto",
]


def simplify_main_exe_stdlib_blocks(text: str) -> str:
    """Replace if (use_cpp_X_stdlib) { cpp } else { c } with unconditional cpp."""
    for name in STDLIB_MODULES:
        pattern = re.compile(
            rf"    if \(use_cpp_{name}_stdlib\) \{{\n"
            rf"        exe\.addCSourceFile\(\.\{{\n"
            rf"            \.file = b\.path\(\"src/vm/vm_stdlib_{name}\.cpp\"\),\n"
            rf"            \.flags = cpp_flags,\n"
            rf"        \}}\);\n"
            rf"        exe\.linkSystemLibrary\(\"c\+\+\);\n"
            rf"    \}}else \{{\n"
            rf"        exe\.addCSourceFile\(\.\{{\n"
            rf"            \.file = b\.path\(\"src/vm/vm_stdlib_{name}\.c\"\),\n"
            rf"            \.flags = c_flags,\n"
            rf"        \}}\);\n"
            rf"    \}}\n",
            re.MULTILINE,
        )
        replacement = (
            f'    exe.addCSourceFile(.{{ .file = b.path("src/vm/vm_stdlib_{name}.cpp"), .flags = cpp_flags }});\n'
        )
        text, n = pattern.subn(replacement, text)
        if n:
            print(f"  simplified main exe stdlib block: {name} ({n})")
    return text


def replace_c_with_cpp(text: str) -> str:
    for name in STDLIB_MODULES:
        old = f'"src/vm/vm_stdlib_{name}.c"'
        new = f'"src/vm/vm_stdlib_{name}.cpp"'
        count = text.count(old)
        if count:
            text = text.replace(old, new)
            print(f"  replaced {count}x vm_stdlib_{name}.c -> .cpp")
    return text


def delete_c_twins() -> int:
    removed = 0
    for name in STDLIB_MODULES:
        path = VM / f"vm_stdlib_{name}.c"
        if path.exists():
            path.unlink()
            print(f"  deleted {path.name}")
            removed += 1
    return removed


def main() -> None:
    text = BUILD.read_text()
    text = simplify_main_exe_stdlib_blocks(text)
    text = replace_c_with_cpp(text)
    BUILD.write_text(text)
    n = delete_c_twins()
    print(f"Done: build.zig updated, {n} .c twins deleted")


if __name__ == "__main__":
    main()

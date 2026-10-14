#!/usr/bin/env python3
"""Wave 4kq: remove dead use_cpp_* options and dual-rail step from build.zig."""

from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build.zig"

DEAD_OPTIONS = [
    "use_cpp_json_stdlib",
    "use_cpp_math_stdlib",
    "use_cpp_string_stdlib",
    "use_cpp_array_stdlib",
    "use_cpp_time_stdlib",
    "use_cpp_io_stdlib",
    "use_cpp_dispatch_stdlib",
    "use_cpp_regex_stdlib",
    "use_cpp_fs_stdlib",
    "use_cpp_net_stdlib",
    "use_cpp_db_stdlib",
    "use_cpp_collections_stdlib",
    "use_cpp_crypto_stdlib",
    "use_cpp_test_runner",
    "use_cpp_xxhash_test",
    "use_cpp_generics_tests",
    "use_cpp_debug_server",
    "use_cpp_repl",
    "use_cpp_formatter",
    "use_cpp_package",
    "use_cpp_docgen",
]

STALE_COMMENT_PATTERNS = [
    r"^[ \t]*// src/ir/ir_serial\.c added conditionally below.*\n",
    r"^[ \t]*// src/ir/ir_utils\.c added conditionally below.*\n",
    r"^[ \t]*// src/codegen/optimizer\.c added conditionally below.*\n",
    r"^[ \t]*// src/codegen/constant_fold\.c added conditionally below.*\n",
    r"^[ \t]*// src/codegen/dce\.c added conditionally below.*\n",
    r"^[ \t]*// src/codegen/copy_prop\.c added conditionally below.*\n",
    r"^[ \t]*// src/codegen/strength_reduce\.c added conditionally below.*\n",
    r"^[ \t]*// src/codegen/bc_peephole\.c added conditionally below.*\n",
    r"^[ \t]*// src/codegen/tail_call\.c added conditionally below.*\n",
    r"^[ \t]*// src/codegen/inline\.c added conditionally below.*\n",
    r"^[ \t]*// src/codegen/devirt\.c added conditionally below.*\n",
    r"^[ \t]*// src/package/package\.c added conditionally below.*\n",
    r"^[ \t]*// src/docgen/\*\.c added conditionally below.*\n",
    r"^[ \t]*// Bytecode Generation[ \t]*// Native Code Generation.*\n",
    r"^[ \t]*// Optimization\n",
    r"^[ \t]*// Utilities\n",
    r"^[ \t]*// Lexer\n",
    r"^[ \t]*// Parser\n",
    r"^[ \t]*// Semantic Analysis\n",
    r"^[ \t]*// IR Generation\n",
    r"^[ \t]*// Platform\n",
    r"^[ \t]*// Module System\n",
]


def remove_dead_options(text: str) -> str:
    for name in DEAD_OPTIONS:
        text = re.sub(
            rf"(?:^[ \t]*//[^\n]*\n)*"
            rf"^[ \t]*const {re.escape(name)} = b\.option\(bool, \"{re.escape(name)}\",\n"
            rf"^[ \t]*\"[^\"]*\"\) orelse (?:true|false);\n",
            "",
            text,
            flags=re.MULTILINE,
        )
    # vm_stdlib discard tuple
    text = re.sub(
        r"^[ \t]*// vm_stdlib is C\+\+-only.*\n"
        r"^[ \t]*_ = \.\{ use_cpp_json_stdlib.*?\};\n",
        "",
        text,
        flags=re.MULTILINE | re.DOTALL,
    )
    # orphaned `_ = use_cpp_*` lines left after option removal
    text = re.sub(
        r"^[ \t]*_ = use_cpp_[a-z_]+;[^\n]*\n",
        "",
        text,
        flags=re.MULTILINE,
    )
    return text


def unwrap_debug_server(text: str) -> str:
    block = (
        "    if (use_cpp_debug_server) {\n"
        "        exe.addCSourceFile(.{\n"
        "            .file = b.path(\"src/debug/debug_server.cpp\"),\n"
        "            .flags = cpp_flags,\n"
        "        });\n"
        "        exe.linkSystemLibrary(\"c++\");\n"
        "    }\n"
    )
    replacement = (
        "    exe.addCSourceFile(.{\n"
        "        .file = b.path(\"src/debug/debug_server.cpp\"),\n"
        "        .flags = cpp_flags,\n"
        "    });\n"
        "    exe.linkSystemLibrary(\"c++\");\n"
    )
    if block not in text:
        raise SystemExit("main exe debug_server block not found")
    text = text.replace(block, replacement, 1)

    repl_block = block.replace("exe.", "test_repl_exe.")
    repl_replacement = replacement.replace("exe.", "test_repl_exe.")
    if repl_block not in text:
        raise SystemExit("test_repl debug_server block not found")
    text = text.replace(repl_block, repl_replacement, 1)
    return text


def remove_dual_rail(text: str) -> str:
    start = text.find("    // ========================================================================\n    // Phase 5: Dual-Rail Consistency Check")
    if start == -1:
        raise SystemExit("dual-rail section not found")
    end = text.find("    // ========================================================================\n    // Phase 6: C++20 Semantic Wrapper Smoke Tests", start)
    if end == -1:
        raise SystemExit("dual-rail end marker not found")
    return text[:start] + text[end:]


def clean_stale_comments(text: str) -> str:
    for pat in STALE_COMMENT_PATTERNS:
        text = re.sub(pat, "", text, flags=re.MULTILINE)
    return text


def assert_clean(text: str) -> None:
    for name in DEAD_OPTIONS:
        if f"const {name} =" in text:
            raise SystemExit(f"stale option {name} remains")
    if "use_cpp_debug_server" in text:
        raise SystemExit("use_cpp_debug_server reference remains")
    if "test-dual-rail" in text:
        raise SystemExit("dual-rail step remains")


def main() -> None:
    text = BUILD.read_text()
    text = remove_dead_options(text)
    text = unwrap_debug_server(text)
    text = remove_dual_rail(text)
    text = clean_stale_comments(text)
    assert_clean(text)
    BUILD.write_text(text)
    print(f"updated {BUILD}")


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Wave 4kp: remove dead cpp20_* rollback flags from build.zig."""

from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build.zig"

# Rollback options removed — C twins deleted; helpers always use C++ sources.
ROLLBACK_OPTIONS = [
    "cpp20_utils",
    "cpp20_parser",
    "cpp20_lexer",
    "cpp20_semantic",
    "cpp20_ir_main",
    "cpp20_ir_ssa",
    "cpp20_codegen_opt",
    "cpp20_codegen_passes",
    "cpp20_codegen_passes2",
    "cpp20_codegen_passes3",
    "cpp20_codegen_bytecode",
    "cpp20_codegen_backends",
]

# Optional smoke-test gates kept (not rollback).
KEEP_OPTIONS = {
    "cpp20_test_framework",
    "cpp20_vm",
    "cpp20_runtime",
    "cpp20_ir",
}


def remove_option_block(text: str) -> str:
    """Remove b.option declarations and preceding comment lines for rollback flags."""
    for name in ROLLBACK_OPTIONS:
        text = re.sub(
            rf"(?:^[ \t]*//[^\n]*\n)*"
            rf"^[ \t]*const {re.escape(name)} = b\.option\(bool, \"{re.escape(name)}\",\n"
            rf"^[ \t]*\"[^\"]*\"\) orelse (?:true|false);\n",
            "",
            text,
            flags=re.MULTILINE,
        )
    text = re.sub(
        r"^[ \t]*// Legacy rollback flags are deprecated[^\n]*\n",
        "",
        text,
        flags=re.MULTILINE,
    )
    return text


def strip_helper_unused_bool_params(text: str) -> str:
    helpers = [
        "addCompilerCoreUtils",
        "addCompilerCoreLexer",
        "addCompilerCoreParser",
        "addCompilerCoreSemantic",
        "addCompilerCoreIrMain",
        "addCompilerCoreIrSsa",
        "addCompilerCoreCodegen",
    ]
    for fn in helpers:
        # Remove `_: bool,` line inside function signature (once per fn definition)
        pattern = (
            rf"(fn {re.escape(fn)}\(\n"
            rf"(?:[^\n]*\n)*?"
            rf")    _: bool,\n"
        )
        text, n = re.subn(pattern, r"\1", text, count=1)
        if n == 0:
            raise SystemExit(f"failed to strip unused bool param from {fn}")
    return text


def fix_call_sites(text: str) -> str:
    replacements = [
        (r", cpp20_utils,", ","),
        (r", cpp20_lexer\)", ")"),
        (r", cpp20_parser,", ","),
        (r", cpp20_semantic,", ","),
        (r", cpp20_ir_main\)", ")"),
        (r", cpp20_ir_ssa,", ","),
    ]
    for pat, repl in replacements:
        text = re.sub(pat, repl, text)

    # Main/tool codegen calls that forwarded rollback vars (all default true except backends)
    text = re.sub(
        r"addCompilerCoreCodegen\(b, (\w+), c_flags, cpp_flags, true, "
        r"cpp20_codegen_opt, cpp20_codegen_passes, cpp20_codegen_passes2, "
        r"cpp20_codegen_passes3, cpp20_codegen_bytecode, cpp20_codegen_backends\)",
        r"addCompilerCoreCodegen(b, \1, c_flags, cpp_flags, true, true, true, true, true, true)",
        text,
    )
    text = re.sub(
        r"addCompilerCoreCodegen\(b, (\w+), c_flags, cpp_flags, true, "
        r"cpp20_codegen_opt, cpp20_codegen_passes, cpp20_codegen_passes2, "
        r"cpp20_codegen_passes3, cpp20_codegen_bytecode, false\)",
        r"addCompilerCoreCodegen(b, \1, c_flags, cpp_flags, true, true, true, true, true, false)",
        text,
    )

    # Other codegen calls: drop leading migration `true` arg (was unused `_ : bool`)
    text = re.sub(
        r"addCompilerCoreCodegen\(b, (\w+), c_flags, cpp_flags, true, ",
        r"addCompilerCoreCodegen(b, \1, c_flags, cpp_flags, ",
        text,
    )
    return text


def unwrap_if_block(text: str, var: str) -> str:
    """Unwrap `if (var) { ... }` when var is a removed always-true rollback flag."""
    marker = f"if ({var}) {{"
    start = text.find(marker)
    if start == -1:
        return text

    body_start = start + len(marker)
    depth = 1
    i = body_start
    while i < len(text) and depth > 0:
        if text[i : i + 1] == "{":
            depth += 1
        elif text[i : i + 1] == "}":
            depth -= 1
        i += 1
    if depth != 0:
        raise SystemExit(f"unbalanced braces unwrapping {var}")

    body = text[body_start : i - 1]
    # Dedent one level (4 spaces)
    dedented_lines = []
    for line in body.split("\n"):
        if line.startswith("    "):
            dedented_lines.append(line[4:])
        else:
            dedented_lines.append(line)
    dedented = "\n".join(dedented_lines)
    if dedented.startswith("\n"):
        dedented = dedented[1:]

    return text[:start] + dedented + text[i:]


def assert_no_stale_refs(text: str) -> None:
    live_patterns = [
        r"const cpp20_(utils|parser|lexer|semantic|ir_main|ir_ssa|codegen_\w+) =",
        r", cpp20_(utils|parser|lexer|semantic|ir_main|ir_ssa|codegen_\w+)[,\)]",
        r"if \(cpp20_semantic\)",
    ]
    for pat in live_patterns:
        if re.search(pat, text):
            raise SystemExit(f"stale live reference matching /{pat}/ remains in build.zig")
    for name in KEEP_OPTIONS:
        if name not in text:
            raise SystemExit(f"expected smoke-test option {name} missing from build.zig")


def main() -> None:
    text = BUILD.read_text()
    text = remove_option_block(text)
    text = strip_helper_unused_bool_params(text)
    text = fix_call_sites(text)
    text = unwrap_if_block(text, "cpp20_semantic")
    assert_no_stale_refs(text)
    BUILD.write_text(text)
    print(f"updated {BUILD}")


if __name__ == "__main__":
    main()

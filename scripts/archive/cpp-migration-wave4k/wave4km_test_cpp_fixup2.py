#!/usr/bin/env python3
"""Wave 4km: additional C++ fixups for test files."""

from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TESTS = ROOT / "tests"

VOID_FN = (
    "vj_once_get",
    "vj_once_get_if_ready",
    "vj_lazy_get",
    "vj_lazy_get_if_ready",
    "vj_lazy_ptr_get",
    "vj_singleton_get",
    "arena_alloc",
    "type_context_create",
    "type_compat_checker_create",
    "vj_cache_get",
    "vj_pipeline_get_result",
    "vj_parray_data",
    "vj_parray_get",
)

ASSIGN_RE = re.compile(
    rf"^(\s*)([\w][\w\s\*]*?\*)\s+(\w+)\s*=\s*({'|'.join(VOID_FN)})\(",
    re.MULTILINE,
)


def fix_void_fn_assignments(text: str) -> str:
    def repl(m: re.Match[str]) -> str:
        if "static_cast" in m.group(0):
            return m.group(0)
        typ = m.group(2).strip()
        return f"{m.group(1)}{typ} {m.group(3)} = static_cast<{typ}>({m.group(4)}("
    return ASSIGN_RE.sub(repl, text)


def fix_cpp_keywords(text: str) -> str:
    text = re.sub(
        r"\bIRInstruction\* and =",
        "IRInstruction* and_inst =",
        text,
    )
    text = re.sub(r"\bir_inst_add_operand\(and,", "ir_inst_add_operand(and_inst,", text)
    text = re.sub(r"\bsimplify_and\(and\)", "simplify_and(and_inst)", text)
    text = re.sub(
        r"\bIRInstruction\* or =",
        "IRInstruction* or_inst =",
        text,
    )
    text = re.sub(r"\bir_inst_add_operand\(or,", "ir_inst_add_operand(or_inst,", text)
    text = re.sub(r"\bsimplify_or\(or\)", "simplify_or(or_inst)", text)
    return text


def fix_compound_literals(text: str) -> str:
    text = re.sub(r"\(Location\)\{", "Location{", text)
    text = re.sub(r"\(VjOnceCell\)\{", "VjOnceCell{", text)
    return text


def fix_ast_param_inits(text: str) -> str:
    if "ASTParam" not in text:
        return text
    return re.sub(
        r'\{"(\w+)", (\d+), "(\w+)", (\d+), false\}',
        r'{.name = "\1", .name_length = \2, .type_name = "\3", .type_name_length = \4, .is_variadic = false}',
        text,
    )


def fix_malloc_casts(text: str) -> str:
    text = re.sub(
        r"(\w+\.items)\s*=\s*malloc\(",
        r"\1 = static_cast<decltype(\1)>(malloc(",
        text,
    )
    return text


def fix_repl_config_init(text: str) -> str:
    old = """    REPLConfig config = {
        .prompt = ">>> ",
        .cont_prompt = "... ",
        .show_tokens = true,
        .show_ast = true,
        .show_timing = true,
        .multiline_mode = false,
        .color_output = false,
        .history_size = 100
    };"""
    new = """    REPLConfig config = {
        .show_tokens = true,
        .show_ast = true,
        .show_ir = false,
        .show_timing = true,
        .multiline_mode = false,
        .color_output = false,
        .syntax_highlight = false,
        .prompt = ">>> ",
        .cont_prompt = "... ",
        .history_size = 100,
        .history_file = nullptr
    };"""
    return text.replace(old, new)


def fix_parser_config_bitmask(text: str) -> str:
    old = "parser_config_enable_feature(&config, VJ_FEATURE_MACROS | VJ_FEATURE_GENERICS | VJ_FEATURE_ASYNC);"
    new = (
        "parser_config_enable_feature(&config, VJ_FEATURE_MACROS);\n"
        "    parser_config_enable_feature(&config, VJ_FEATURE_GENERICS);\n"
        "    parser_config_enable_feature(&config, VJ_FEATURE_ASYNC);"
    )
    return text.replace(old, new)


def process(path: Path) -> None:
    orig = path.read_text()
    text = orig
    text = fix_void_fn_assignments(text)
    text = fix_cpp_keywords(text)
    text = fix_compound_literals(text)
    text = fix_ast_param_inits(text)
    text = fix_malloc_casts(text)
    if path.name == "test_parser_config.cpp":
        text = fix_parser_config_bitmask(text)
    if path.name == "test_repl.cpp":
        text = fix_repl_config_init(text)
    if text != orig:
        path.write_text(text)
        print(f"  fixed {path.relative_to(ROOT)}")


def main() -> None:
    for path in sorted(TESTS.rglob("*.cpp")):
        process(path)


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Wave 4km: batch C++ fixups for remaining test compile errors."""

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
    "vj_cache_array_get",
    "vj_lazy_array_get",
    "vj_soa_get",
)

VOID_PTR_VARS = ("arg", "ptr", "ptr2", "new_ptr")

ASSIGN_VOID_FN = re.compile(
    rf"^(\s*)([\w][\w\s\*]*?\*)\s+(\w+)\s*=\s*({'|'.join(VOID_FN)})\(",
    re.MULTILINE,
)

ASSIGN_ARENA = re.compile(
    r"^(\s*)([\w][\w\s\*]*?\*)\s+(\w+)\s*=\s*arena_alloc\(",
    re.MULTILINE,
)

ASSIGN_VOID_VAR = re.compile(
    rf"^(\s*)([\w][\w\s\*]*?\*)\s+(\w+)\s*=\s*({'|'.join(VOID_PTR_VARS)})\s*;",
    re.MULTILINE,
)


def cast_assign(match: re.Match[str], fn: str) -> str:
    if "static_cast" in match.group(0):
        return match.group(0)
    typ = match.group(2).strip()
    return f"{match.group(1)}{typ} {match.group(3)} = static_cast<{typ}>({fn}("


def fix_void_fn_assignments(text: str) -> str:
    def repl(m: re.Match[str]) -> str:
        return cast_assign(m, m.group(4))
    return ASSIGN_VOID_FN.sub(repl, text)


def fix_arena_alloc(text: str) -> str:
    def repl(m: re.Match[str]) -> str:
        return cast_assign(m, "arena_alloc")
    return ASSIGN_ARENA.sub(repl, text)


def fix_void_var_assignments(text: str) -> str:
    def repl(m: re.Match[str]) -> str:
        if "static_cast" in m.group(0):
            return m.group(0)
        typ = m.group(2).strip()
        var = m.group(4)
        return f"{m.group(1)}{typ} {m.group(3)} = static_cast<{typ}>({var});"
    return ASSIGN_VOID_VAR.sub(repl, text)


def fix_cpp_alt_keywords(text: str) -> str:
    replacements = (
        (r"\bIRInstruction\* xor =", "IRInstruction* xor_inst ="),
        (r"\bir_inst_add_operand\(xor,", "ir_inst_add_operand(xor_inst,"),
        (r"\bsimplify_xor\(xor\)", "simplify_xor(xor_inst)"),
    )
    for pat, rep in replacements:
        text = re.sub(pat, rep, text)
    return text


def fix_ast_param_fields(text: str) -> str:
    return text.replace(
        ".type_name_length = 3, .is_variadic = false}",
        ".type_name_length = 3, .type_expr = nullptr, .is_variadic = false, .default_expr = nullptr}",
    )


def fix_ast_compare_flags(text: str) -> str:
    return text.replace(
        "AST_CMP_IGNORE_LOCATION | AST_CMP_IGNORE_PARENS",
        "static_cast<ASTCompareFlags>(AST_CMP_IGNORE_LOCATION | AST_CMP_IGNORE_PARENS)",
    )


def fix_location_init(text: str) -> str:
    return text.replace("Location{1, 1, 0, 4}", "Location{1, 1, 0}")


def fix_repl_malloc(text: str) -> str:
    return text.replace(
        "static_cast<decltype(comps.items)>(malloc(sizeof(REPLCompletion) * 3);",
        "static_cast<decltype(comps.items)>(malloc(sizeof(REPLCompletion) * 3));",
    )


def fix_mem_integration_once_cell(text: str) -> str:
    return text.replace(
        "cells[i] = (VjOnceCell)VJ_ONCE_CELL_INIT;",
        "cells[i] = VJ_ONCE_CELL_INIT;",
    )


def fix_obj_size_extern(text: str) -> str:
    old_strings = """// Forward declarations for optimized string functions
extern void vj_opt_string_init(VjOptString* s, const char* data, size_t length);
extern void vj_opt_string_destroy(VjOptString* s);
extern bool vj_opt_string_equals(const VjOptString* a, const VjOptString* b);"""
    new_strings = """extern "C" {
void vj_opt_string_init(VjOptString* s, const char* data, size_t length);
void vj_opt_string_destroy(VjOptString* s);
bool vj_opt_string_equals(const VjOptString* a, const VjOptString* b);
}"""
    text = text.replace(old_strings, new_strings)
    return text


def fix_static_cast_parens(text: str) -> str:
    lines = []
    for line in text.splitlines():
        if "static_cast" in line and line.rstrip().endswith(";"):
            opens = line.count("(")
            closes = line.count(")")
            if opens > closes:
                missing = opens - closes
                line = line.rstrip()[:-1] + (")" * missing) + ";"
        lines.append(line)
    if text.endswith("\n"):
        return "\n".join(lines) + "\n"
    return "\n".join(lines)


def fix_calloc_assignments(text: str) -> str:
    return text.replace(
        "g_task_arr = calloc(100, sizeof(int));",
        "g_task_arr = static_cast<int*>(calloc(100, sizeof(int)));",
    )


def fix_global_arena_assignments(text: str) -> str:
    casts = (
        ("g_type_ctx", "TypeContext*"),
        ("g_compat_checker", "TypeCompatChecker*"),
    )
    for var, typ in casts:
        old = f"{var} = arena_alloc("
        new = f"{var} = static_cast<{typ}>(arena_alloc("
        if old in text and new not in text:
            text = text.replace(old, new)
    return text


def fix_ffi_abs(text: str) -> str:
    if "ffi_function_bind((void*)abs" not in text:
        return text
    if "test_c_abs" not in text:
        text = text.replace(
            "// Test Macros",
            "static int test_c_abs(int n) { return n < 0 ? -n : n; }\n\n// Test Macros",
        )
    return text.replace("(void*)abs", "(void*)test_c_abs").replace('"abs"', '"test_c_abs"')


def fix_linter_rule_init(text: str) -> str:
    if "VjLintRule custom" not in text:
        return text
    old = """    VjLintRule custom = {
        .id = VJ_RULE_CUSTOM_BASE + 1,
        .name = "todo-in-string",
        .description = "Detects TODO in string literals",
        .category = VJ_LINT_CAT_BEST_PRACTICE,
        .default_severity = VJ_LINT_INFO,
        .visit_expr = custom_rule_visit_expr,
        .fixable = false,
    };"""
    new = """    VjLintRule custom = {
        .id = static_cast<VjLintRuleId>(VJ_RULE_CUSTOM_BASE + 1),
        .name = "todo-in-string",
        .description = "Detects TODO in string literals",
        .category = VJ_LINT_CAT_BEST_PRACTICE,
        .default_severity = VJ_LINT_INFO,
        .init = nullptr,
        .finalize = nullptr,
        .visit_expr = custom_rule_visit_expr,
        .visit_stmt = nullptr,
        .visit_decl = nullptr,
        .fixable = false,
        .config = nullptr,
    };"""
    text = text.replace(old, new)
    return text.replace(
        "vj_linter_get_rule(linter, VJ_RULE_CUSTOM_BASE + 1)",
        "vj_linter_get_rule(linter, static_cast<VjLintRuleId>(VJ_RULE_CUSTOM_BASE + 1))",
    )


def process(path: Path) -> None:
    orig = path.read_text()
    text = orig
    text = fix_void_fn_assignments(text)
    text = fix_arena_alloc(text)
    text = fix_void_var_assignments(text)
    text = fix_cpp_alt_keywords(text)
    text = fix_ast_param_fields(text)
    text = fix_ast_compare_flags(text)
    text = fix_location_init(text)
    text = fix_mem_integration_once_cell(text)
    text = fix_global_arena_assignments(text)
    text = fix_calloc_assignments(text)
    text = fix_static_cast_parens(text)

    if path.name == "test_repl.cpp":
        text = fix_repl_malloc(text)
    if path.name == "test_obj_size.cpp":
        text = fix_obj_size_extern(text)
    if path.name == "test_ffi.cpp":
        text = fix_ffi_abs(text)
    if path.name == "test_linter.cpp":
        text = fix_linter_rule_init(text)

    if text != orig:
        path.write_text(text)
        print(f"  fixed {path.relative_to(ROOT)}")


def main() -> None:
    for path in sorted(TESTS.rglob("*.cpp")):
        process(path)


if __name__ == "__main__":
    main()

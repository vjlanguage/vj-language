#!/usr/bin/env python3
"""Check the explicit AST/type capability matrix against source enums."""

from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[3]

ENUMS = {
    "ast_type": (ROOT / "include/vj/ast.hpp", "ASTTypeExprKind", "AST_TYPE_"),
    "expression": (ROOT / "include/vj/ast.hpp", "ASTExprType", "EXPR_"),
    "statement": (ROOT / "include/vj/ast.hpp", "ASTStmtType", "STMT_"),
    "declaration": (ROOT / "include/vj/ast.hpp", "ASTDeclType", "DECL_"),
    "pattern": (ROOT / "include/vj/ast.hpp", "ASTPatternKind", "PATTERN_"),
    "type": (ROOT / "include/vj/type.hpp", "TypeKind", "TYPE_"),
}

MATRIX = {
    "ast_type": {
        "AST_TYPE_PRIMITIVE", "AST_TYPE_NAMED", "AST_TYPE_GENERIC_PARAM",
        "AST_TYPE_APPLIED", "AST_TYPE_ARRAY", "AST_TYPE_FUNCTION",
        "AST_TYPE_NULLABLE", "AST_TYPE_UNION", "AST_TYPE_POINTER",
        "AST_TYPE_REFERENCE",
    },
    "expression": {
        "EXPR_INTEGER", "EXPR_FLOAT", "EXPR_STRING", "EXPR_INTERPOLATED",
        "EXPR_BOOL", "EXPR_NULL", "EXPR_IDENTIFIER", "EXPR_BINARY",
        "EXPR_UNARY", "EXPR_TERNARY", "EXPR_GROUPING", "EXPR_CALL",
        "EXPR_INDEX", "EXPR_MEMBER", "EXPR_SCOPE_ACCESS", "EXPR_ARRAY",
        "EXPR_TUPLE", "EXPR_STRUCT", "EXPR_OBJECT", "EXPR_ASSIGNMENT",
        "EXPR_DESTRUCT_ASSIGN", "EXPR_LAMBDA", "EXPR_COMPTIME",
        "EXPR_MACRO_CALL", "EXPR_MATCH", "EXPR_CAST",
    },
    "statement": {
        "STMT_EXPRESSION", "STMT_BLOCK", "STMT_IF", "STMT_WHILE", "STMT_FOR",
        "STMT_FOR_IN", "STMT_RETURN", "STMT_THROW", "STMT_BREAK",
        "STMT_CONTINUE", "STMT_DEFER", "STMT_EMPTY", "STMT_COMPTIME",
        "STMT_DECL", "STMT_TRY",
    },
    "declaration": {
        "DECL_VARIABLE", "DECL_FUNCTION", "DECL_STRUCT", "DECL_ENUM",
        "DECL_INTERFACE", "DECL_IMPL", "DECL_DESTRUCTURE", "DECL_MACRO",
        "DECL_IMPORT", "DECL_EXPORT", "DECL_MODULE", "DECL_TYPE_ALIAS",
    },
    "pattern": {
        "PATTERN_WILDCARD", "PATTERN_LITERAL", "PATTERN_IDENTIFIER",
        "PATTERN_ARRAY", "PATTERN_TUPLE", "PATTERN_STRUCT", "PATTERN_VARIANT",
        "PATTERN_RANGE", "PATTERN_OR", "PATTERN_GUARD",
    },
    "type": {
        "TYPE_VOID", "TYPE_NULL", "TYPE_BOOL", "TYPE_INT", "TYPE_FLOAT",
        "TYPE_STRING", "TYPE_ARRAY", "TYPE_FUNCTION", "TYPE_STRUCT",
        "TYPE_INTERFACE", "TYPE_UNION", "TYPE_POINTER", "TYPE_REFERENCE",
        "TYPE_ANY", "TYPE_OBJECT", "TYPE_NEVER", "TYPE_UNKNOWN", "TYPE_ERROR", "TYPE_VAR",
        "TYPE_ALIAS",
    },
}

OWNERS = {
    "clone": ["src/parser/ast_clone.cpp"],
    "compare": ["src/parser/ast_compare.cpp"],
    "visitor": ["src/parser/ast_visitor.cpp"],
    "formatter": ["src/format/formatter.cpp"],
    "visualizer": ["src/parser/ast_visualizer.cpp"],
    "resolver": ["src/semantic/resolver.cpp", "src/semantic/semantic_analyzer.cpp"],
    "type": ["src/semantic/type_checker.cpp", "src/semantic/semantic_analyzer.cpp"],
    "macro": ["src/semantic/macro_expand.cpp"],
    "comptime": ["src/semantic/comptime_eval.cpp"],
    "ir": ["src/ir/ir_builder.cpp"],
    "bytecode": ["src/codegen/bytecode_emitter.cpp", "src/codegen/bytecode.cpp"],
    "vm": ["src/vm/interpreter.cpp", "src/vm/vm.cpp"],
    "native": ["src/codegen/native_codegen.cpp", "src/codegen/llvm_backend.cpp"],
}

CASE_OWNERS = {
    "ast_type": ["src/format/formatter.cpp"],
    "expression": ["src/format/formatter.cpp", "src/parser/ast_visualizer.cpp"],
    "statement": ["src/format/formatter.cpp", "src/parser/ast_visualizer.cpp"],
    "declaration": ["src/format/formatter.cpp", "src/parser/ast_visualizer.cpp"],
    "pattern": ["src/format/formatter.cpp", "src/parser/ast_visualizer.cpp"],
}

# These passes consume AST nodes directly.  A declared owner file is not
# enough: every retained AST kind must have an explicit dispatch case, or the
# matrix gate must fail before a default/no-op branch can hide the omission.
LIFECYCLE_CASE_OWNERS = {
    "ast_type": [
        "src/parser/ast_clone.cpp",
        "src/parser/ast_compare.cpp",
        "src/parser/ast_visitor.cpp",
    ],
    "expression": [
        "src/parser/ast_clone.cpp",
        "src/parser/ast_compare.cpp",
        "src/parser/ast_visitor.cpp",
    ],
    "statement": [
        "src/parser/ast_clone.cpp",
        "src/parser/ast_compare.cpp",
        "src/parser/ast_visitor.cpp",
    ],
    "declaration": [
        "src/parser/ast_clone.cpp",
        "src/parser/ast_compare.cpp",
        "src/parser/ast_visitor.cpp",
    ],
    "pattern": [
        "src/parser/ast_clone.cpp",
        "src/parser/ast_compare.cpp",
        "src/parser/ast_visitor.cpp",
    ],
}

SEMANTIC_TYPE_CASE_OWNERS = {
    "type": ["src/semantic/type.cpp"],
}

IR_CASE_OWNERS = {
    "ast_type": ["src/ir/ir_builder.cpp"],
    "expression": ["src/ir/ir_builder.cpp"],
    "statement": ["src/ir/ir_builder.cpp"],
    "declaration": ["src/ir/ir_builder.cpp"],
    "pattern": ["src/ir/ir_builder.cpp"],
    "type": ["src/ir/ir_builder.cpp"],
}

SEMANTIC_CASE_OWNERS = {
    "ast_type": ["src/semantic/type_checker.cpp"],
    "expression": ["src/semantic/type_checker.cpp"],
    "statement": ["src/semantic/type_checker.cpp"],
    "declaration": ["src/semantic/semantic_analyzer.cpp"],
    "pattern": ["src/semantic/type_checker.cpp"],
}

# Product-path regression owners for expression AST kinds. These are explicit
# test functions rather than source-only claims, so a removed or renamed
# VM/native contract fails the matrix immediately.
RUNTIME_TEST_OWNERS = {
    "expression": {
        "EXPR_INTEGER": "native_pipeline_runs_primitive_type_contract",
        "EXPR_FLOAT": "native_pipeline_runs_primitive_type_contract",
        "EXPR_STRING": "native_pipeline_runs_primitive_type_contract",
        "EXPR_INTERPOLATED": "native_pipeline_runs_string_interpolation_contract",
        "EXPR_BOOL": "native_pipeline_runs_primitive_type_contract",
        "EXPR_NULL": "native_pipeline_runs_null_type_function_contract_in_vm_and_native",
        "EXPR_IDENTIFIER": "native_pipeline_runs_identifier_expression_contract",
        "EXPR_BINARY": "native_pipeline_runs_core_expression_contract",
        "EXPR_UNARY": "native_pipeline_runs_core_expression_contract",
        "EXPR_TERNARY": "native_pipeline_runs_core_expression_contract",
        "EXPR_GROUPING": "native_pipeline_runs_grouping_expression_contract",
        "EXPR_CALL": "native_pipeline_runs_direct_dispatch_callback_contract",
        "EXPR_INDEX": "native_pipeline_runs_tuple_runtime_contract_in_vm_and_native",
        "EXPR_MEMBER": "native_pipeline_runs_struct_function_field_contract",
        "EXPR_SCOPE_ACCESS": "native_pipeline_runs_scope_access_expression_contract",
        "EXPR_ARRAY": "native_pipeline_runs_array_literal_composition_contract",
        "EXPR_TUPLE": "native_pipeline_runs_tuple_runtime_contract_in_vm_and_native",
        "EXPR_STRUCT": "native_pipeline_runs_struct_function_field_contract",
        "EXPR_OBJECT": "native_pipeline_runs_object_literal_composition_contract",
        "EXPR_ASSIGNMENT": "native_pipeline_runs_mutating_operator_contracts_in_vm_and_native",
        "EXPR_DESTRUCT_ASSIGN": "native_pipeline_runs_canonical_destructuring_assignment_contract",
        "EXPR_LAMBDA": "native_pipeline_runs_lambda_expression_contract",
        "EXPR_COMPTIME": "native_pipeline_runs_comptime_expression_contract",
        "EXPR_MACRO_CALL": "native_pipeline_runs_macro_call_expression_contract",
        "EXPR_MATCH": "native_pipeline_runs_match_literal_lowering_contract",
        "EXPR_CAST": "native_pipeline_runs_any_cast_narrow_contract",
    },
    "statement": {
        "STMT_EXPRESSION": "native_pipeline_runs_expression_statement_contract",
        "STMT_BLOCK": "native_pipeline_runs_block_statement_contract",
        "STMT_IF": "native_pipeline_runs_if_statement_contract",
        "STMT_WHILE": "native_pipeline_runs_while_statement_contract",
        "STMT_FOR": "native_pipeline_runs_for_statement_contract",
        "STMT_FOR_IN": "native_pipeline_runs_for_in_statement_contract",
        "STMT_RETURN": "native_pipeline_runs_return_statement_contract",
        "STMT_THROW": "native_pipeline_runs_native_untyped_exception_contract",
        "STMT_BREAK": "native_pipeline_runs_break_statement_contract",
        "STMT_CONTINUE": "native_pipeline_runs_continue_statement_contract",
        "STMT_DEFER": "native_pipeline_runs_defer_statement_contract",
        "STMT_EMPTY": "native_pipeline_runs_empty_statement_contract",
        "STMT_COMPTIME": "native_pipeline_rejects_unmaterialized_comptime_inputs",
        "STMT_DECL": "native_pipeline_runs_declaration_statement_contract",
        "STMT_TRY": "native_pipeline_runs_native_nested_finally_control_flow_contract",
    },
    "declaration": {
        "DECL_VARIABLE": "native_pipeline_runs_declaration_statement_contract",
        "DECL_FUNCTION": "native_pipeline_runs_function_declaration_contract",
        "DECL_STRUCT": "native_pipeline_runs_struct_declaration_contract",
        "DECL_ENUM": "native_pipeline_runs_enum_declaration_contract",
        "DECL_INTERFACE": "native_pipeline_runs_interface_declaration_contract",
        "DECL_IMPL": "native_pipeline_runs_impl_declaration_contract",
        "DECL_DESTRUCTURE": "native_pipeline_runs_declaration_destructuring_contract",
        "DECL_MACRO": "native_pipeline_runs_macro_declaration_contract",
        "DECL_IMPORT": "native_pipeline_runs_import_binding_contract",
        "DECL_EXPORT": "native_pipeline_runs_reexport_contract_in_vm_and_native",
        "DECL_MODULE": "native_pipeline_runs_nested_module_declaration_contract",
        "DECL_TYPE_ALIAS": "native_pipeline_runs_primitive_type_alias_contract_in_vm_and_native",
    },
    "pattern": {
        "PATTERN_WILDCARD": "native_pipeline_runs_match_literal_lowering_contract",
        "PATTERN_LITERAL": "native_pipeline_runs_match_literal_lowering_contract",
        "PATTERN_IDENTIFIER": "native_pipeline_runs_match_literal_lowering_contract",
        "PATTERN_ARRAY": "native_pipeline_runs_for_in_statement_contract",
        "PATTERN_TUPLE": "native_pipeline_runs_for_in_statement_contract",
        "PATTERN_STRUCT": "native_pipeline_runs_struct_pattern_contract",
        "PATTERN_VARIANT": "native_pipeline_runs_variant_pattern_contract",
        "PATTERN_RANGE": "native_pipeline_runs_range_pattern_contract",
        "PATTERN_OR": "native_pipeline_runs_or_pattern_contract",
        "PATTERN_GUARD": "native_pipeline_runs_guard_pattern_contract",
    },
    "ast_type": {
        "AST_TYPE_PRIMITIVE": "native_pipeline_runs_primitive_type_contract",
        "AST_TYPE_NAMED": "native_pipeline_runs_primitive_type_alias_contract_in_vm_and_native",
        "AST_TYPE_GENERIC_PARAM": "native_pipeline_runs_generic_pair_contract",
        "AST_TYPE_APPLIED": "native_pipeline_runs_generic_pair_contract",
        "AST_TYPE_ARRAY": "native_pipeline_runs_array_type_contract",
        "AST_TYPE_FUNCTION": "native_pipeline_runs_function_type_callback_contract_in_vm_and_native",
        "AST_TYPE_NULLABLE": "native_pipeline_runs_null_type_function_contract_in_vm_and_native",
        "AST_TYPE_UNION": "native_pipeline_runs_inline_union_type_contract",
        "AST_TYPE_POINTER": "native_pipeline_runs_generic_pointer_reference_type_contract_in_vm_and_native",
        "AST_TYPE_REFERENCE": "native_pipeline_runs_generic_pointer_reference_type_contract_in_vm_and_native",
    },
    "type": {
        "TYPE_VOID": "native_pipeline_runs_void_type_callback_contract_in_vm_and_native",
        "TYPE_NULL": "native_pipeline_runs_null_type_function_contract_in_vm_and_native",
        "TYPE_BOOL": "native_pipeline_runs_primitive_type_contract",
        "TYPE_INT": "native_pipeline_runs_primitive_type_contract",
        "TYPE_FLOAT": "native_pipeline_runs_primitive_type_contract",
        "TYPE_STRING": "native_pipeline_runs_primitive_type_contract",
        "TYPE_ARRAY": "native_pipeline_runs_array_type_contract",
        "TYPE_FUNCTION": "native_pipeline_runs_function_type_callback_contract_in_vm_and_native",
        "TYPE_STRUCT": "native_pipeline_runs_struct_function_field_contract",
        "TYPE_INTERFACE": "native_pipeline_runs_interface_declaration_contract",
        "TYPE_UNION": "native_pipeline_runs_inline_union_type_contract",
        "TYPE_POINTER": "native_pipeline_runs_generic_pointer_reference_type_contract_in_vm_and_native",
        "TYPE_REFERENCE": "native_pipeline_runs_generic_pointer_reference_type_contract_in_vm_and_native",
        "TYPE_ANY": "native_pipeline_runs_json_any_runtime_flow",
        "TYPE_OBJECT": "native_pipeline_runs_object_type_annotation_contract",
        "TYPE_NEVER": "native_pipeline_runs_never_type_contract_in_vm_and_native",
        "TYPE_UNKNOWN": "native_pipeline_rejects_unknown_type_at_ir_boundary",
        "TYPE_ERROR": "native_pipeline_rejects_unknown_type_at_ir_boundary",
        "TYPE_VAR": "native_pipeline_runs_generic_pair_contract",
        "TYPE_ALIAS": "native_pipeline_runs_primitive_type_alias_contract_in_vm_and_native",
    },
}

NATIVE_LOWERED_IR_OPCODES = {
    # Native closure lowering rewrites these before LLVM translation.
    "IR_LOAD_CAPTURE",
    "IR_STORE_CAPTURE",
}

EXPLICIT_IR_REJECTIONS = {
    "EXPR_COMPTIME": "Unmaterialized comptime block reached runtime IR generation",
    "EXPR_MACRO_CALL": "Unexpanded language macro call reached runtime IR generation",
    "STMT_COMPTIME": "Unmaterialized comptime statement reached runtime IR generation",
    "DECL_DESTRUCTURE": "Top-level destructuring declarations are not supported by native IR",
}

DISPATCH_DEFAULT_CONTRACTS = {
    "expression dispatcher": "Unsupported expression type",
    "statement dispatcher": "Unsupported statement type",
    "declaration dispatcher": "Unsupported top-level declaration kind in native IR",
    "type dispatcher": "Unsupported type conversion",
}


def enum_members(path: Path, enum_name: str, prefix: str) -> set[str]:
    text = path.read_text()
    scoped = re.search(rf"\benum\s+class\s+{re.escape(enum_name)}\b", text)
    if scoped:
        opening = text.find("{", scoped.end())
        closing = text.find("};", opening)
        if opening < 0 or closing < 0:
            raise RuntimeError(f"cannot locate enum body for {enum_name} in {path}")
        body = text[opening + 1 : closing]
    else:
        end_marker = re.search(rf"\}}\s*{re.escape(enum_name)}\s*;", text)
        if not end_marker:
            raise RuntimeError(f"cannot locate {enum_name} in {path}")
        start = text.rfind("typedef enum", 0, end_marker.start())
        opening = text.find("{", start, end_marker.start())
        if start < 0 or opening < 0:
            raise RuntimeError(f"cannot locate enum body for {enum_name} in {path}")
        body = text[opening + 1 : end_marker.start()]
    return set(re.findall(rf"^\s*({re.escape(prefix)}[A-Z0-9_]+)\b", body, re.MULTILINE))


def source_text(paths: list[str]) -> str:
    return "\n".join((ROOT / path).read_text() for path in paths)


def missing_case_contracts(
    family: str,
    paths: list[str],
    texts: dict[str, str] | None = None,
    label: str = "",
) -> list[str]:
    failures: list[str] = []
    for path in paths:
        text = texts[path] if texts is not None else (ROOT / path).read_text()
        for kind in sorted(MATRIX[family]):
            if not re.search(rf"\bcase\s+{re.escape(kind)}\s*:", text):
                prefix = f"{label}: " if label else ""
                failures.append(f"{prefix}{path}: missing {family} case for {kind}")
    return failures


def check_mutation_probe() -> list[str]:
    """Prove that removing a real dispatch case makes the gate fail."""
    path = "src/parser/ast_clone.cpp"
    original = (ROOT / path).read_text()
    mutated = re.sub(r"\bcase\s+EXPR_OBJECT\s*:", "", original)
    if mutated == original:
        return ["mutation probe: could not remove EXPR_OBJECT from clone source"]
    failures = missing_case_contracts(
        "expression", [path], {path: mutated}, "mutation probe"
    )
    if not failures:
        return ["mutation probe: removing EXPR_OBJECT did not fail the case gate"]
    return []


def main() -> int:
    failures: list[str] = []
    rows: list[tuple[str, str, str]] = []
    for family, (path, enum_name, prefix) in ENUMS.items():
        actual = enum_members(path, enum_name, prefix)
        expected = MATRIX[family]
        missing = sorted(actual - expected)
        stale = sorted(expected - actual)
        if missing:
            failures.append(f"{family}: unclassified enum members: {', '.join(missing)}")
        if stale:
            failures.append(f"{family}: stale matrix members: {', '.join(stale)}")
        for kind in sorted(actual & expected):
            rows.append((family, kind, "classified"))

    for owner, paths in OWNERS.items():
        missing_files = [path for path in paths if not (ROOT / path).exists()]
        if missing_files:
            failures.append(f"{owner}: missing owner files: {', '.join(missing_files)}")

    for family, paths in CASE_OWNERS.items():
        failures.extend(missing_case_contracts(family, paths))

    for family, paths in LIFECYCLE_CASE_OWNERS.items():
        failures.extend(missing_case_contracts(family, paths, label="lifecycle"))

    for family, paths in SEMANTIC_TYPE_CASE_OWNERS.items():
        failures.extend(missing_case_contracts(family, paths, label="semantic type"))

    failures.extend(check_mutation_probe())

    for family, paths in IR_CASE_OWNERS.items():
        for path in paths:
            text = (ROOT / path).read_text()
            for kind in sorted(MATRIX[family]):
                if not re.search(rf"\bcase\s+{re.escape(kind)}\s*:", text):
                    failures.append(f"{path}: missing IR {family} case for {kind}")

    for family, paths in SEMANTIC_CASE_OWNERS.items():
        for path in paths:
            text = (ROOT / path).read_text()
            for kind in sorted(MATRIX[family]):
                if not re.search(rf"\bcase\s+{re.escape(kind)}\s*:", text):
                    failures.append(f"{path}: missing semantic {family} case for {kind}")

    runtime_test_text = (ROOT / "tests/codegen/test_native_pipeline.cpp").read_text()
    runtime_test_names = set(re.findall(r"\bTEST\(([^)]+)\)", runtime_test_text))
    runtime_registered_names = set(re.findall(r"\bRUN_TEST\(([^)]+)\)", runtime_test_text))
    for family, owners in RUNTIME_TEST_OWNERS.items():
        for kind in sorted(MATRIX[family]):
            owner = owners.get(kind)
            if not owner:
                failures.append(f"runtime: missing product-test owner for {kind}")
            elif owner not in runtime_test_names:
                failures.append(f"runtime: {kind} owner test does not exist: {owner}")
            elif owner not in runtime_registered_names:
                failures.append(f"runtime: {kind} owner test is not registered: {owner}")

    builder_text = (ROOT / "src/ir/ir_builder.cpp").read_text()
    builder_opcodes = set(re.findall(r"ir_inst_create\((IR_[A-Z0-9_]+)", builder_text))
    backend_cases = {
        "bytecode": (ROOT / "src/codegen/bytecode_emitter.cpp").read_text(),
        "native": (ROOT / "src/codegen/llvm_backend.cpp").read_text(),
    }
    for opcode in sorted(builder_opcodes):
        if not re.search(rf"\bcase\s+{re.escape(opcode)}\s*:", backend_cases["bytecode"]):
            failures.append(f"bytecode emitter: missing IR case for builder opcode {opcode}")
        if opcode not in NATIVE_LOWERED_IR_OPCODES and not re.search(
            rf"\bcase\s+{re.escape(opcode)}\s*:", backend_cases["native"]
        ):
            failures.append(f"native backend: missing IR case for builder opcode {opcode}")

    emitter_text = backend_cases["bytecode"]
    emitter_start = emitter_text.index("static void emit_instruction")
    emitter_end = emitter_text.index("BCModule* bc_emit_module", emitter_start)
    product_emitter_text = emitter_text[emitter_start:emitter_end]
    vm_text = (ROOT / "src/vm/interpreter.cpp").read_text()
    emitted_bytecode_opcodes = set(
        re.findall(
            r"bc_emit_op(?:_[a-z0-9]+)?\([^,]+,\s*(BC_[A-Z0-9_]+)",
            product_emitter_text,
        )
    )
    opcode_aliases = dict(
        re.findall(r"^\s*#define\s+(OP_[A-Z0-9_]+)\s+(BC_[A-Z0-9_]+)", vm_text, re.MULTILINE)
    )
    vm_supported_opcodes = set(re.findall(r"\bVJ_CASE\((BC_[A-Z0-9_]+)\)", vm_text))
    vm_supported_opcodes.update(
        opcode_aliases[alias]
        for alias in re.findall(r"\bVJ_CASE\((OP_[A-Z0-9_]+)\)", vm_text)
        if alias in opcode_aliases
    )
    vm_supported_opcodes.update(re.findall(r"\bcase\s+(BC_[A-Z0-9_]+)\s*:", vm_text))
    for opcode in sorted(emitted_bytecode_opcodes - vm_supported_opcodes):
        failures.append(f"VM interpreter: missing case for emitted bytecode opcode {opcode}")

    for kind, marker in EXPLICIT_IR_REJECTIONS.items():
        if marker not in builder_text:
            failures.append(f"IR builder: {kind} lacks an explicit rejection contract")
    for owner, marker in DISPATCH_DEFAULT_CONTRACTS.items():
        if marker not in builder_text:
            failures.append(f"IR builder: {owner} lacks an explicit default error")

    if 'emitter_error(ctx, "Unsupported IR instruction")' not in emitter_text:
        failures.append("bytecode emitter: unknown IR default does not report an error")
    if not re.search(
        r'default:\s*set_error\("Unsupported IR opcode: %d",\s*inst->opcode\)',
        backend_cases["native"],
    ):
        failures.append("native backend: unknown IR default does not report an error")

    print(f"VJ AST pass matrix: {len(rows)} classified enum kinds")
    print(f"Pass owners checked: {len(OWNERS)}")
    print(f"Case owners checked: {sum(len(paths) for paths in CASE_OWNERS.values())}")
    print(
        "Lifecycle case owners checked: "
        f"{sum(len(paths) for paths in LIFECYCLE_CASE_OWNERS.values())}"
    )
    print(
        "Semantic type case owners checked: "
        f"{sum(len(paths) for paths in SEMANTIC_TYPE_CASE_OWNERS.values())}"
    )
    print(f"IR case owners checked: {sum(len(paths) for paths in IR_CASE_OWNERS.values())}")
    print(f"Semantic case owners checked: {sum(len(paths) for paths in SEMANTIC_CASE_OWNERS.values())}")
    print(f"Runtime product-test owners checked: {sum(len(owners) for owners in RUNTIME_TEST_OWNERS.values())}")
    print(f"Runtime product-test registrations checked: {len(runtime_registered_names)}")
    print(f"Builder IR opcodes checked across backends: {len(builder_opcodes)}")
    print(f"Emitted bytecode opcodes checked in VM: {len(emitted_bytecode_opcodes)}")
    print("Unknown IR default paths checked: bytecode error + native error")
    print(f"Explicit AST-to-IR rejection contracts checked: {len(EXPLICIT_IR_REJECTIONS)}")
    print(f"AST dispatcher default error contracts checked: {len(DISPATCH_DEFAULT_CONTRACTS)}")
    print("Mutation probe checked: removed lifecycle case must fail")
    if failures:
        for failure in failures:
            print(f"ERROR: {failure}")
        return 1
    print("Every AST/type enum kind has an explicit matrix row.")
    print("Every required pass has a declared source owner.")
    return 0


if __name__ == "__main__":
    sys.exit(main())

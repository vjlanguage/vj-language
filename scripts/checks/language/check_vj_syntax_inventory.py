#!/usr/bin/env python3
"""Generate and validate one auditable row for every VJ token and grammar rule."""

from pathlib import Path
import re
import sys


ROOT = Path(__file__).resolve().parents[3]
TOKEN_HEADER = ROOT / "include/vj/token.hpp"
GRAMMAR_HEADER = ROOT / "include/vj/vj_grammar.hpp"
AST_HEADER = ROOT / "include/vj/ast.hpp"
TYPE_HEADER = ROOT / "include/vj/type.hpp"
OUTPUT = ROOT / "docs/plan/vj-language-syntax-inventory-generated.md"

STATUSES = {"executable", "syntax-only", "reserved", "mixed", "diagnostic", "audit-required"}


def enum_members(text: str, pattern: str, end_marker: str) -> list[str]:
    block = text.split(end_marker, 1)[0]
    return re.findall(pattern, block)


def named_enum_members(path: Path, enum_name: str, prefix: str) -> list[str]:
    text = path.read_text()
    scoped = re.search(rf"\benum\s+class\s+{re.escape(enum_name)}\b", text)
    if scoped:
        opening = text.find("{", scoped.end())
        closing = text.find("};", opening)
        if opening < 0 or closing < 0:
            raise RuntimeError(f"cannot locate enum body for {enum_name} in {path}")
        body = text[opening + 1 : closing]
    else:
        end = re.search(rf"\}}\s*{re.escape(enum_name)}\s*;", text)
        if not end:
            raise RuntimeError(f"cannot locate {enum_name} in {path}")
        start = text.rfind("typedef enum", 0, end.start())
        opening = text.find("{", start, end.start())
        body = text[opening + 1 : end.start()]
    return re.findall(rf"^\s*({re.escape(prefix)}[A-Z0-9_]+)\b", body, re.MULTILINE)


def token_status(name: str) -> tuple[str, str, str, str]:
    if name.startswith("TOKEN_PP_"):
        return "syntax-only", "preprocessor", "src/parser/preprocessor.cpp", "tests/doctest/parser/test_token_stream.cpp"
    if name in {"TOKEN_KW_USE", "TOKEN_KW_TYPEOF", "TOKEN_KW_INSTANCEOF",
                "TOKEN_KW_NEW", "TOKEN_KW_DELETE", "TOKEN_KW_SUPER"}:
        return "reserved", "parser diagnostic", "src/parser/llstar_parser.cpp", "tests/doctest/parser/test_parser.cpp"
    if name in {"TOKEN_ERROR"}:
        return "diagnostic", "lexer error path", "src/lexer/lexer.cpp", "tests/lexer"
    if name in {"TOKEN_EOF", "TOKEN_NEWLINE", "TOKEN_LINE_COMMENT", "TOKEN_BLOCK_COMMENT"}:
        return "syntax-only", "lexical boundary", "src/lexer/lexer.cpp", "tests/lexer"
    if name.startswith("TOKEN_KW_"):
        return "executable", "keyword declaration/parser", "src/parser/llstar_parser.cpp", "tests/doctest/parser/test_parser.cpp"
    if name.startswith("TOKEN_") and name in {
        "TOKEN_LPAREN", "TOKEN_RPAREN", "TOKEN_LBRACE", "TOKEN_RBRACE",
        "TOKEN_LBRACKET", "TOKEN_RBRACKET", "TOKEN_SEMICOLON", "TOKEN_COLON",
        "TOKEN_COMMA", "TOKEN_DOT", "TOKEN_SCOPE", "TOKEN_ARROW", "TOKEN_FAT_ARROW",
        "TOKEN_ELLIPSIS", "TOKEN_AT", "TOKEN_NEWLINE",
    }:
        return "syntax-only", "grammar punctuation", "src/parser/vj_grammar.cpp", "tests/doctest/parser/test_parser.cpp"
    if name == "TOKEN_POWER":
        return "executable", "power operator parser/semantic/native lowering", "src/parser/expression.cpp; src/semantic/type_compat.cpp; src/codegen/native_codegen.cpp", "tests/misc/testOperatorPowerContract.vj; tests/doctest/parser/test_advanced_operators.cpp"
    if name == "TOKEN_QUESTION":
        return "executable", "ternary operator parser/semantic/native lowering", "src/parser/expression.cpp; src/semantic/type_compat.cpp; src/codegen/native_codegen.cpp", "tests/misc/testExecutableOperatorMatrixContract.vj; tests/doctest/parser/test_advanced_operators.cpp"
    if name.startswith("TOKEN_") and name in {
        "TOKEN_DOT_DOT", "TOKEN_DOT_DOT_EQ",
    }:
        return "mixed", "for-in range parser/semantic/native lowering; reserved general expression", "src/parser/statement.cpp; src/parser/llstar_parser.cpp; src/semantic/type_checker.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/misc/testForLoopContract.vj; tests/misc/testRangeReservedInvalid.vj; tests/misc/testInclusiveRangeReservedInvalid.vj; tests/doctest/parser/test_advanced_operators.cpp"
    if name in {"TOKEN_QUESTION_DOT", "TOKEN_QUESTION_QUESTION", "TOKEN_QUESTION_COLON"}:
        fixtures = {
            "TOKEN_QUESTION_DOT": "tests/misc/testOptionalChainContract.vj",
            "TOKEN_QUESTION_QUESTION": "tests/misc/testNullCoalesceContract.vj",
            "TOKEN_QUESTION_COLON": "tests/misc/testElvisOperatorContract.vj",
        }
        return "executable", "nullable operator parser/semantic/IR lowering", "src/parser/expression.cpp; src/semantic/type_checker.cpp; src/ir/ir_builder.cpp", f"tests/doctest/parser/test_advanced_operators.cpp; {fixtures[name]}"
    if name.startswith("TOKEN_") and "QUESTION" in name:
        return "audit-required", "operator capability matrix", "src/parser/expression.cpp", "docs/plan/vj-language-operator-capability-matrix.md"
    if name.startswith("TOKEN_") and name in {
        "TOKEN_INTEGER", "TOKEN_FLOAT", "TOKEN_HEX", "TOKEN_BINARY", "TOKEN_OCTAL",
        "TOKEN_STRING", "TOKEN_STRING_PART", "TOKEN_INTERP_START", "TOKEN_INTERP_END",
        "TOKEN_CHAR", "TOKEN_IDENTIFIER",
    }:
        return "executable", "literal/identifier parser", "src/lexer/lexer.cpp", "tests/doctest/parser/test_parser.cpp"
    if name.startswith("TOKEN_"):
        return "executable", "operator/delimiter parser", "src/parser/expression.cpp", "tests/doctest/parser/test_operators.cpp"
    return "audit-required", "unclassified token", "include/vj/token.hpp", "docs/plan/vj-language-syntax-inventory-generated.md"


def rule_status(name: str) -> tuple[str, str, str, str]:
    if name in {"RULE_TRAIT_ITEM", "RULE_IMPL_ITEM", "RULE_GENERIC_PARAMS", "RULE_GENERIC_ARGS"}:
        return "executable", "typed grammar action", "src/parser/vj_grammar_actions.cpp", "tests/doctest/parser/test_llstar_parser.cpp"
    if name in {"RULE_TRY_STMT", "RULE_THROW_STMT"}:
        return "executable", "exception control-flow lowering", "src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/codegen/native_pipeline_test.cpp"
    if name in {"RULE_TYPEOF_EXPR", "RULE_NEW_EXPR", "RULE_DELETE_EXPR"}:
        return "reserved", "parser diagnostic", "src/parser/expression.cpp", "tests/doctest/parser/test_parser.cpp"
    return "executable", "grammar rule and parser", "src/parser/vj_grammar.cpp; src/parser/llstar_parser.cpp", "tests/doctest/parser/test_parser.cpp"


def ast_status(name: str) -> tuple[str, str, str, str]:
    if name == "STMT_COMPTIME":
        return "reserved", "reserved statement form; use expression-level comptime", "src/semantic/type_checker.cpp; src/ir/ir_builder.cpp", "tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "STMT_EXPRESSION":
        return "executable", "expression statement AST", "src/semantic/semantic_analyzer.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "STMT_BLOCK":
        return "executable", "scoped block statement AST", "src/parser/statement.cpp; src/semantic/resolver.cpp; src/semantic/type_checker.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "STMT_IF":
        return "executable", "conditional branch statement AST", "src/parser/statement.cpp; src/semantic/resolver.cpp; src/semantic/type_checker.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "STMT_WHILE":
        return "executable", "while loop statement AST", "src/parser/llstar_parser.cpp; src/semantic/resolver.cpp; src/semantic/type_checker.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "STMT_FOR":
        return "executable", "C-style for loop statement AST", "src/parser/llstar_parser.cpp; src/semantic/resolver.cpp; src/semantic/type_checker.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "STMT_FOR_IN":
        return "executable", "collection/range for-in statement AST", "src/parser/statement.cpp; src/semantic/resolver.cpp; src/semantic/type_checker.cpp; src/ir/ir_builder.cpp; src/codegen/bytecode_emitter.cpp; src/vm/interpreter.cpp; src/codegen/native_codegen.cpp", "tests/doctest/parser/test_for_loop_enhancements.cpp; tests/misc/testForLoopContract.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "STMT_RETURN":
        return "executable", "return control-flow statement AST", "src/parser/statement.cpp; src/semantic/resolver.cpp; src/semantic/type_checker.cpp; src/ir/ir_builder.cpp; src/codegen/bytecode_emitter.cpp; src/vm/interpreter.cpp; src/codegen/native_codegen.cpp", "tests/doctest/parser/test_parser.cpp; tests/runtime/test_finally_execution.cpp; tests/misc/testReturnStatementNativeContract.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "STMT_BREAK":
        return "executable", "break control-flow statement AST", "src/parser/statement.cpp; src/semantic/resolver.cpp; src/semantic/type_checker.cpp; src/ir/ir_builder.cpp; src/codegen/bytecode_emitter.cpp; src/vm/interpreter.cpp; src/codegen/native_codegen.cpp", "tests/doctest/parser/test_for_loop_enhancements.cpp; tests/misc/testBreakStatementNativeContract.vj; tests/misc/testDeferControlFlowContract.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "STMT_CONTINUE":
        return "executable", "continue control-flow statement AST", "src/parser/statement.cpp; src/semantic/resolver.cpp; src/semantic/type_checker.cpp; src/ir/ir_builder.cpp; src/codegen/bytecode_emitter.cpp; src/vm/interpreter.cpp; src/codegen/native_codegen.cpp", "tests/doctest/parser/test_for_loop_enhancements.cpp; tests/misc/testContinueStatementNativeContract.vj; tests/misc/testDeferControlFlowContract.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "STMT_DEFER":
        return "executable", "deferred-scope-cleanup statement AST", "src/parser/statement.cpp; src/parser/ast_clone.cpp; src/parser/ast_visitor.cpp; src/semantic/semantic_analyzer.cpp; src/semantic/macro_expand.cpp; src/ir/ir_builder.cpp; src/codegen/bytecode_emitter.cpp; src/vm/interpreter.cpp; src/codegen/native_codegen.cpp", "tests/control_flow/test_defer.cpp; tests/misc/testDeferStatementNativeContract.vj; tests/misc/testDeferControlFlowContract.vj; tests/misc/testDeferTryFinallyContract.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "STMT_EMPTY":
        return "executable", "empty no-op statement AST", "src/parser/statement.cpp; src/parser/ast_clone.cpp; src/parser/ast_compare.cpp; src/parser/ast_visitor.cpp; src/semantic/semantic_analyzer.cpp; src/semantic/type_checker.cpp; src/ir/ir_builder.cpp; src/format/formatter.cpp", "tests/doctest/parser/test_parser.cpp; tests/doctest/parser/test_llstar_parser.cpp; tests/misc/testEmptyStatementNativeContract.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "STMT_DECL":
        return "executable", "declaration wrapper statement AST", "src/parser/ast.cpp; src/parser/ast_clone.cpp; src/parser/ast_compare.cpp; src/parser/ast_visitor.cpp; src/semantic/resolver.cpp; src/semantic/semantic_analyzer.cpp; src/semantic/type_checker.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/parser/test_parser.cpp; tests/doctest/parser/test_for_loop_enhancements.cpp; tests/misc/testDeclarationStatementNativeContract.vj; tests/misc/testDeclarationDestructuringContract.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "DECL_VARIABLE":
        return "executable", "variable declaration AST", "src/parser/ast.cpp; src/parser/ast_clone.cpp; src/parser/ast_compare.cpp; src/parser/ast_visitor.cpp; src/semantic/resolver.cpp; src/semantic/semantic_analyzer.cpp; src/semantic/type_checker.cpp; src/semantic/comptime_eval.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/parser/test_parser.cpp; tests/doctest/parser/test_ast_clone.cpp; tests/misc/testDeclarationStatementNativeContract.vj; tests/misc/testDeclarationDestructuringContract.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "DECL_FUNCTION":
        return "executable", "function declaration AST", "src/parser/ast.cpp; src/parser/ast_clone.cpp; src/parser/ast_compare.cpp; src/parser/ast_visitor.cpp; src/parser/vj_grammar_actions.cpp; src/semantic/resolver.cpp; src/semantic/semantic_analyzer.cpp; src/semantic/type_checker.cpp; src/semantic/comptime_eval.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/parser/test_parser.cpp; tests/doctest/parser/test_ast_clone.cpp; tests/misc/testFunctionDeclarationNativeContract.vj; tests/misc/testDefaultParameterContract.vj; tests/misc/testGenericPairNativeContract.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "DECL_STRUCT":
        return "executable", "struct declaration AST", "src/parser/ast.cpp; src/parser/ast_clone.cpp; src/parser/ast_compare.cpp; src/parser/ast_visitor.cpp; src/parser/vj_grammar_actions.cpp; src/semantic/resolver.cpp; src/semantic/semantic_analyzer.cpp; src/semantic/type_checker.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/parser/test_module_parsing.cpp; tests/doctest/parser/test_ast_clone.cpp; tests/misc/testStructDeclarationNativeContract.vj; tests/misc/testDeclarationDestructuringContract.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "DECL_ENUM":
        return "executable", "enum declaration AST", "src/parser/ast.cpp; src/parser/ast_clone.cpp; src/parser/ast_compare.cpp; src/parser/ast_visitor.cpp; src/parser/vj_grammar_actions.cpp; src/semantic/resolver.cpp; src/semantic/semantic_analyzer.cpp; src/semantic/type_checker.cpp; src/semantic/comptime_eval.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/parser/test_llstar_parser.cpp; tests/doctest/parser/test_ast_clone.cpp; tests/misc/testEnumDeclarationNativeContract.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "DECL_INTERFACE":
        return "executable", "interface declaration AST", "src/parser/ast.cpp; src/parser/ast_clone.cpp; src/parser/ast_compare.cpp; src/parser/ast_visitor.cpp; src/parser/vj_grammar_actions.cpp; src/semantic/resolver.cpp; src/semantic/semantic_analyzer.cpp; src/semantic/type_checker.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/parser/test_llstar_parser.cpp; tests/doctest/parser/test_ast_clone.cpp; tests/misc/testInterfaceDeclarationNativeContract.vj; tests/misc/testGenericImplSemanticContract.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "DECL_IMPL":
        return "executable", "impl block declaration AST", "src/parser/ast.cpp; src/parser/ast_clone.cpp; src/parser/ast_compare.cpp; src/parser/ast_visitor.cpp; src/parser/vj_grammar_actions.cpp; src/semantic/resolver.cpp; src/semantic/semantic_analyzer.cpp; src/semantic/type_checker.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/parser/test_llstar_parser.cpp; tests/doctest/parser/test_ast_clone.cpp; tests/misc/testImplDeclarationNativeContract.vj; tests/misc/testGenericAliasImplNativeContract.vj; tests/misc/testImplOperatorOverloadContract.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "DECL_MACRO":
        return "executable", "language macro declaration and expansion AST", "src/parser/ast.cpp; src/parser/ast_clone.cpp; src/parser/ast_compare.cpp; src/parser/ast_visitor.cpp; src/parser/vj_grammar_decls.cpp; src/parser/llstar_parser.cpp; src/semantic/macro_expand.cpp; src/semantic/semantic_analyzer.cpp; src/semantic/resolver.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/parser/test_parser.cpp; tests/doctest/parser/test_ast_clone.cpp; tests/misc/testMacroDeclarationNativeContract.vj; tests/misc/testLanguageMacroExpressionContract.vj; tests/misc/testLanguageMacroHygieneContract.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "DECL_IMPORT":
        return "executable", "module import declaration and binding AST", "src/parser/ast.cpp; src/parser/ast_clone.cpp; src/parser/ast_compare.cpp; src/parser/ast_visitor.cpp; src/parser/vj_grammar_decls.cpp; src/parser/llstar_parser.cpp; src/module/module_parser.cpp; src/module/module.cpp; src/semantic/resolver.cpp; src/semantic/semantic_analyzer.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/parser/test_import.cpp; tests/doctest/parser/test_llstar_parser.cpp; tests/doctest/parser/test_ast_clone.cpp; tests/misc/testImportBindingContract.vj; tests/bugs/testReexportContract.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "DECL_EXPORT":
        return "executable", "export and re-export declaration AST", "src/parser/ast.cpp; src/parser/ast_clone.cpp; src/parser/ast_compare.cpp; src/parser/ast_visitor.cpp; src/parser/vj_grammar_decls.cpp; src/parser/llstar_parser.cpp; src/module/module_parser.cpp; src/module/module.cpp; src/semantic/resolver.cpp; src/semantic/semantic_analyzer.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/parser/test_export_parsing.cpp; tests/doctest/parser/test_llstar_parser.cpp; tests/doctest/parser/test_ast_clone.cpp; tests/bugs/testReexportContract.vj; tests/misc/testReexportedGenericAliasImplNativeContract.vj; tests/misc/testNamespaceReexportedGenericAliasImplNativeContract.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "DECL_MODULE":
        return "executable", "inline module declaration and scope AST", "src/parser/ast.cpp; src/parser/ast_clone.cpp; src/parser/ast_compare.cpp; src/parser/ast_visitor.cpp; src/parser/vj_grammar_decls.cpp; src/parser/llstar_parser.cpp; src/module/module_parser.cpp; src/semantic/resolver.cpp; src/semantic/semantic_analyzer.cpp; src/semantic/linter.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/parser/test_module_parsing.cpp; tests/doctest/parser/test_llstar_parser.cpp; tests/doctest/parser/test_ast_clone.cpp; tests/misc/testNestedModuleContract.vj; tests/misc/testScopeAccessExpressionNativeContract.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "DECL_TYPE_ALIAS":
        return "executable", "type alias declaration and instantiation AST", "src/parser/ast.cpp; src/parser/ast_clone.cpp; src/parser/ast_compare.cpp; src/parser/ast_visitor.cpp; src/parser/vj_grammar_decls.cpp; src/parser/llstar_parser.cpp; src/semantic/resolver.cpp; src/semantic/semantic_analyzer.cpp; src/semantic/type_checker.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/parser/test_func_type_syntax.cpp; tests/doctest/parser/test_llstar_parser.cpp; tests/doctest/parser/test_ast_clone.cpp; tests/bugs/testFuncTypeAliasCrossModule.vj; tests/bugs/testGenericPointerReferenceModuleContract.vj; tests/misc/testGenericAliasImplNativeContract.vj; tests/misc/testImportedGenericAliasImplNativeContract.vj; tests/misc/testNamespaceImportedGenericAliasImplNativeContract.vj; tests/misc/testReexportedGenericAliasImplNativeContract.vj; tests/misc/testNamespaceReexportedGenericAliasImplNativeContract.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name in {"TYPE_VOID", "TYPE_NULL", "TYPE_BOOL", "TYPE_INT", "TYPE_FLOAT", "TYPE_STRING"}:
        return "executable", "primitive type semantic and native lowering", "include/vj/type.hpp; src/semantic/resolver.cpp; src/semantic/type.cpp; src/semantic/type_compat.cpp; src/semantic/type_checker.cpp; src/semantic/type_infer.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/parser/test_func_type_syntax.cpp; tests/misc/testPrimitiveTypeContract.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "TYPE_ARRAY":
        return "executable", "array type semantic and native aggregate lowering", "include/vj/type.hpp; src/semantic/resolver.cpp; src/semantic/type.cpp; src/semantic/type_compat.cpp; src/semantic/type_checker.cpp; src/semantic/type_infer.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/parser/test_func_type_syntax.cpp; tests/doctest/parser/test_llstar_parser.cpp; tests/bugs/testFixedArrayType.vj; tests/bugs/testArrayUnionInference.vj; tests/misc/testArrayTypeContract.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "TYPE_FUNCTION":
        return "executable", "function type semantic and callable ABI lowering", "include/vj/type.hpp; src/semantic/resolver.cpp; src/semantic/type.cpp; src/semantic/type_compat.cpp; src/semantic/type_checker.cpp; src/semantic/type_infer.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/parser/test_func_type_syntax.cpp; tests/doctest/parser/test_llstar_parser.cpp; tests/misc/testFunctionDeclarationNativeContract.vj; tests/misc/testLambdaExpressionNativeContract.vj; tests/misc/testComptimeClosureValueContract.vj; tests/misc/testExplicitGenericCallClosureContract.vj; tests/misc/testImportedClosureTransportContract.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "TYPE_STRUCT":
        return "executable", "struct type semantic and aggregate identity lowering", "include/vj/type.hpp; src/semantic/resolver.cpp; src/semantic/type.cpp; src/semantic/type_compat.cpp; src/semantic/type_checker.cpp; src/semantic/semantic_analyzer.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/parser/test_module_parsing.cpp; tests/doctest/parser/test_ast_clone.cpp; tests/misc/testStructDeclarationNativeContract.vj; tests/misc/testGenericFunctionFieldSpecializationContract.vj; tests/bugs/testAnyStructArrayIRContract.vj; tests/bugs/testCrossModuleStructAccess.vj; tests/bugs/testFuncArrayFieldCrossModule.vj; tests/misc/testTypedCatchImportedGenericAliasContract.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "TYPE_INTERFACE":
        return "executable", "interface type semantic and implementation compatibility", "include/vj/type.hpp; src/semantic/resolver.cpp; src/semantic/type.cpp; src/semantic/type_compat.cpp; src/semantic/type_checker.cpp; src/semantic/semantic_analyzer.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/parser/test_llstar_parser.cpp; tests/doctest/parser/test_ast_clone.cpp; tests/misc/testInterfaceDeclarationNativeContract.vj; tests/misc/testInterfaceExecutionContract.vj; tests/misc/testGenericImplSemanticContract.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "TYPE_UNION":
        return "executable", "union type semantic composition and native type matching", "include/vj/type.hpp; src/semantic/resolver.cpp; src/semantic/type.cpp; src/semantic/type_compat.cpp; src/semantic/type_checker.cpp; src/semantic/type_infer.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/parser/test_func_type_syntax.cpp; tests/doctest/parser/test_llstar_parser.cpp; tests/bugs/testUnionTypeContract.vj; tests/bugs/testArrayUnionInference.vj; tests/misc/testExplicitUnionGenericCall.vj; tests/misc/testGenericUnionAnyCompositionContract.vj; tests/misc/testGenericNullableUnionAnyContract.vj; tests/misc/testTypedCatchUnionNullableContract.vj; tests/misc/testTypedCatchAppliedUnionNullableContract.vj; tests/misc/testMatchUnionPayloadNarrowingContract.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "TYPE_POINTER":
        return "executable", "pointer type semantic composition and native signature transport", "include/vj/type.hpp; src/semantic/resolver.cpp; src/semantic/type.cpp; src/semantic/type_compat.cpp; src/semantic/type_checker.cpp; src/semantic/type_infer.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/parser/test_func_type_syntax.cpp; tests/doctest/parser/test_llstar_parser.cpp; tests/bugs/testPointerTypeMissingPointeeInvalid.vj; tests/bugs/testReferenceTypeContract.vj; tests/misc/testGenericPointerReferenceArgumentContract.vj; tests/bugs/testGenericPointerReferenceModuleContract.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "TYPE_REFERENCE":
        return "executable", "reference type semantic composition and native signature transport", "include/vj/type.hpp; src/semantic/resolver.cpp; src/semantic/type.cpp; src/semantic/type_compat.cpp; src/semantic/type_checker.cpp; src/semantic/type_infer.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/parser/test_func_type_syntax.cpp; tests/doctest/parser/test_llstar_parser.cpp; tests/bugs/testReferenceTypeMissingPointeeInvalid.vj; tests/bugs/testReferenceTypeContract.vj; tests/misc/testGenericPointerReferenceArgumentContract.vj; tests/bugs/testGenericPointerReferenceModuleContract.vj; tests/misc/testDereferenceValueOperatorReservedInvalid.vj; tests/misc/testPointerValueOperatorsReservedInvalid.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "TYPE_ANY":
        return "executable", "dynamic any semantic, tagged boxing, aggregate transport, and native ABI", "include/vj/type.hpp; src/semantic/resolver.cpp; src/semantic/type.cpp; src/semantic/type_compat.cpp; src/semantic/type_checker.cpp; src/semantic/type_infer.cpp; src/semantic/semantic_analyzer.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp; src/runtime/vj_native_runtime.hpp; src/codegen/llvm_backend.cpp", "tests/bugs/testAnyStructBoxingContract.vj; tests/bugs/testAnyStructArrayIRContract.vj; tests/bugs/testGenericNullableArrayAnyContract.vj; tests/bugs/testCrossModuleHeterogeneousAggregateContract.vj; tests/bugs/testCrossModuleGenericAggregateContract.vj; tests/misc/testGenericUnionAnyCompositionContract.vj; tests/misc/testGenericNullableUnionAnyContract.vj; tests/misc/testGenericNullableAnyClosureContract.vj; tests/misc/testArrayNestedDynamicMutationContract.vj; tests/misc/testTypedCatchDynamicAnyContract.vj; tests/misc/testAnyStructFieldAccessContract.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "TYPE_OBJECT":
        return "executable", "open object type annotation, literal inference, subtype of any, and dynamic member ABI", "include/vj/type.hpp; src/semantic/resolver.cpp; src/semantic/type.cpp; src/semantic/type_compat.cpp; src/semantic/type_checker.cpp; src/semantic/type_infer.cpp; src/semantic/semantic_analyzer.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp; src/runtime/vj_native_runtime.hpp; engine/vj/cpp/std/json.vj; engine/vj/cpp/std/object.vj", "tests/misc/testObjectTypeAnnotationContract.vj; tests/misc/testObjectVsAnyAssignInvalid.vj; tests/misc/testStdObjectModuleContract.vj; tests/misc/testObjectLiteralCompositionContract.vj; tests/misc/testOptionalChainContract.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "TYPE_NEVER":
        return "executable", "bottom type resolution, non-returning control flow, and compatibility", "include/vj/type.hpp; src/semantic/resolver.cpp; src/semantic/semantic_analyzer.cpp; src/semantic/type.cpp; src/semantic/type_compat.cpp; src/semantic/type_checker.cpp; src/semantic/type_infer.cpp; src/semantic/type_guard.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/parser/test_func_type_syntax.cpp; tests/doctest/parser/test_llstar_parser.cpp; tests/misc/testNeverTypeContract.vj; tests/misc/testTypedCatchRethrowContract.vj; tests/misc/testNativeFinallyRethrowContract.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "TYPE_UNKNOWN":
        return "executable", "internal inference placeholder, dynamic pattern propagation, and refinement", "include/vj/type.hpp; src/semantic/type.cpp; src/semantic/type_compat.cpp; src/semantic/type_checker.cpp; src/semantic/type_infer.cpp; src/semantic/type_guard.cpp; src/semantic/semantic_analyzer.cpp; src/ir/ir_builder.cpp", "tests/semantic/test_type.cpp; tests/doctest/semantic/type_checker_test.cpp; tests/semantic/test_type_infer.cpp; tests/doctest/semantic/type_compat_test.cpp; tests/misc/testGenericCallStructLiteralInferenceContract.vj; tests/misc/testGenericCallStructLiteralCompoundInferenceContract.vj; tests/bugs/testArrayUnionInference.vj; tests/misc/testGenericNullableArrayContract.vj; tests/misc/testGenericEnumObjectArrayInferenceContract.vj; tests/misc/testUnknownTypeSurfaceInvalid.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "TYPE_ERROR":
        return "executable", "internal error sentinel, diagnostic propagation, and invalid-program rejection", "include/vj/type.hpp; src/parser/llstar_error_recovery.cpp; src/semantic/resolver.cpp; src/semantic/semantic_error.cpp; src/semantic/semantic_analyzer.cpp; src/semantic/type.cpp; src/semantic/type_compat.cpp; src/semantic/type_checker.cpp; src/semantic/type_infer.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/parser/test_llstar_parser.cpp; tests/doctest/parser/test_error_suggest.cpp; tests/semantic/test_type.cpp; tests/doctest/semantic/type_checker_test.cpp; tests/semantic/test_type_infer.cpp; tests/doctest/semantic/type_compat_test.cpp; tests/semantic/test_semantic_error.cpp; tests/semantic/test_semantic_analyzer.cpp; tests/misc/testUnknownTypeSurfaceInvalid.vj; tests/misc/testArrayElementTypeMismatchInvalid.vj; tests/bugs/testGenericTypeInvalid.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "TYPE_VAR":
        return "executable", "generic type-variable lifecycle, unification, substitution, and constraint ownership", "include/vj/type.hpp; src/semantic/type.cpp; src/semantic/type_compat.cpp; src/semantic/type_infer.cpp; src/semantic/type_checker.cpp; src/semantic/resolver.cpp; src/semantic/semantic_analyzer.cpp; src/ir/ir_builder.cpp", "tests/semantic/test_type.cpp; tests/semantic/test_type_infer.cpp; tests/doctest/semantic/type_compat_test.cpp; tests/doctest/unit/test_generics.cpp; tests/doctest/unit/test_generics_semantic.cpp; tests/misc/testGenericCallStructLiteralInferenceContract.vj; tests/misc/testGenericCallStructLiteralCompoundInferenceContract.vj; tests/misc/testGenericNullableArrayContract.vj; tests/misc/testGenericNullableUnionAnyContract.vj; tests/bugs/testNestedGenericStructLiteralCompositionContract.vj; tests/bugs/testGenericFunctionTypeArgumentInvalid.vj; tests/misc/testGenericFunctionCallConstraintInvalid.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "TYPE_ALIAS":
        return "executable", "alias identity, generic/applied substitution, cross-module ownership, and native identity", "include/vj/type.hpp; src/semantic/type.cpp; src/semantic/type_compat.cpp; src/semantic/type_infer.cpp; src/semantic/type_checker.cpp; src/semantic/resolver.cpp; src/semantic/semantic_analyzer.cpp; src/semantic/type_interner.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/parser/test_func_type_syntax.cpp; tests/doctest/parser/test_llstar_parser.cpp; tests/doctest/semantic/test_type_alias_semantic.cpp; tests/semantic/test_semantic_analyzer.cpp; tests/doctest/unit/test_generics.cpp; tests/bugs/testFuncTypeAliasCrossModule.vj; tests/bugs/testGenericPointerReferenceModuleContract.vj; tests/misc/testGenericAliasImplNativeContract.vj; tests/misc/testImportedGenericAliasImplNativeContract.vj; tests/misc/testNamespaceImportedGenericAliasImplNativeContract.vj; tests/misc/testReexportedGenericAliasImplNativeContract.vj; tests/misc/testNamespaceReexportedGenericAliasImplNativeContract.vj; tests/misc/testTypedCatchReexportedGenericAliasContract.vj; tests/misc/testTypedCatchMultiHopReexportContract.vj; tests/bugs/testReexportedFuncArrayStructCall.vj; tests/bugs/testReexportedFuncArrayStructField.vj; tests/doctest/codegen/native_pipeline_test.cpp"
    if name in {"STMT_THROW", "STMT_TRY"}:
        return "executable", "exception control-flow AST", "src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/codegen/native_pipeline_test.cpp"
    if name in {"EXPR_ARRAY", "EXPR_TUPLE", "EXPR_STRUCT", "EXPR_OBJECT"}:
        return "executable", "literal composition AST", "src/semantic/semantic_analyzer.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/codegen/native_pipeline_test.cpp"
    if name in {"EXPR_INTEGER", "EXPR_FLOAT", "EXPR_STRING", "EXPR_INTERPOLATED", "EXPR_BOOL", "EXPR_NULL"}:
        return "executable", "scalar literal AST", "src/parser/expression.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/codegen/native_pipeline_test.cpp"
    if name in {"EXPR_CALL", "EXPR_INDEX", "EXPR_MEMBER"}:
        return "executable", "value access and call AST", "src/semantic/semantic_analyzer.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/codegen/native_pipeline_test.cpp"
    if name in {"EXPR_UNARY", "EXPR_TERNARY", "EXPR_GROUPING"}:
        return "executable", "expression structure AST", "src/parser/expression.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "EXPR_BINARY":
        return "executable", "operator matrix AST", "src/parser/expression.cpp; src/semantic/semantic_analyzer.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/codegen/native_pipeline_test.cpp; docs/plan/vj-language-operator-capability-matrix.md"
    if name in {"EXPR_ASSIGNMENT", "EXPR_DESTRUCT_ASSIGN"}:
        return "executable", "assignment AST", "src/semantic/semantic_analyzer.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "DECL_DESTRUCTURE":
        return "executable", "declaration pattern AST", "src/semantic/type_checker.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "EXPR_MATCH":
        return "executable", "match expression AST", "src/semantic/type_checker.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "EXPR_IDENTIFIER":
        return "executable", "identifier resolution AST", "src/semantic/semantic_analyzer.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "EXPR_SCOPE_ACCESS":
        return "executable", "qualified scope access AST", "src/semantic/resolver.cpp; src/semantic/type_checker.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "EXPR_LAMBDA":
        return "executable", "lambda and closure AST", "src/semantic/semantic_analyzer.cpp; src/semantic/type_checker.cpp; src/semantic/comptime_eval.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "EXPR_COMPTIME":
        return "executable", "comptime expression AST", "src/semantic/type_checker.cpp; src/semantic/comptime_eval.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "EXPR_MACRO_CALL":
        return "executable", "language macro call AST", "src/semantic/macro_expand.cpp; src/semantic/semantic_analyzer.cpp; src/semantic/type_checker.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/codegen/native_pipeline_test.cpp"
    if name in {"PATTERN_WILDCARD", "PATTERN_LITERAL", "PATTERN_IDENTIFIER"}:
        return "executable", "basic pattern AST", "src/semantic/type_checker.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/codegen/native_pipeline_test.cpp"
    if name in {"PATTERN_ARRAY", "PATTERN_TUPLE"}:
        return "executable", "sequence pattern AST", "src/semantic/type_checker.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "PATTERN_STRUCT":
        return "executable", "struct pattern AST", "src/semantic/type_checker.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "PATTERN_VARIANT":
        return "executable", "enum variant pattern AST", "src/semantic/type_checker.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "PATTERN_RANGE":
        return "executable", "range pattern AST", "src/parser/expression.cpp; src/semantic/semantic_analyzer.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "PATTERN_OR":
        return "executable", "OR pattern AST", "src/semantic/semantic_analyzer.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/codegen/native_pipeline_test.cpp"
    if name == "PATTERN_GUARD":
        return "executable", "guard pattern AST", "src/semantic/type_checker.cpp; src/semantic/semantic_analyzer.cpp; src/ir/ir_builder.cpp; src/codegen/native_codegen.cpp", "tests/doctest/codegen/native_pipeline_test.cpp"
    return "audit-required", "AST lifecycle and execution passes", "scripts/checks/language/check_vj_ast_pass_matrix.py", "scripts/checks/language/check_vj_ast_pass_matrix.py"


def rows() -> list[tuple[str, str, str, str, str, str, str]]:
    token_text = TOKEN_HEADER.read_text()
    grammar_text = GRAMMAR_HEADER.read_text()
    tokens = enum_members(token_text, r"\b(TOKEN_[A-Z0-9_]+)\s*(?:,|=)", "} VJTokenType")
    rules = enum_members(grammar_text, r"\b(RULE_[A-Z0-9_]+)\s*(?:,|=)", "} VJRuleID")
    output = []
    for name in tokens:
        status, owner, source, test = token_status(name)
        output.append(("token", name, status, owner, source, test, "include/vj/token.hpp"))
    for name in rules:
        status, owner, source, test = rule_status(name)
        output.append(("rule", name, status, owner, source, test, "include/vj/vj_grammar.hpp"))
    ast_enums = [
        ("expression", AST_HEADER, "ASTExprType", "EXPR_"),
        ("statement", AST_HEADER, "ASTStmtType", "STMT_"),
        ("declaration", AST_HEADER, "ASTDeclType", "DECL_"),
        ("pattern", AST_HEADER, "ASTPatternKind", "PATTERN_"),
        ("type", TYPE_HEADER, "TypeKind", "TYPE_"),
    ]
    for family, path, enum_name, prefix in ast_enums:
        for name in named_enum_members(path, enum_name, prefix):
            status, capability, source, test = ast_status(name)
            output.append(("ast-kind", name, status, capability, source, test, str(path.relative_to(ROOT))))
    return output


def render(items: list[tuple[str, str, str, str, str, str, str]]) -> str:
    lines = [
        "# VJ Syntax Inventory (Generated)",
        "",
        "> Generated by `scripts/checks/language/check_vj_syntax_inventory.py`; do not edit manually.",
        "> Every row names one source item, its capability state, owner, test evidence, and definition source.",
        "",
        "Status values: `executable` (runtime-owned), `syntax-only` (grammar/lexical",
        "ownership without a runtime value), `reserved` (accepted only to emit a",
        "stable diagnostic), `diagnostic` (lexer/parser error token), and",
        "`audit-required` (explicitly tracked gap requiring downstream review).",
        "",
        "| Kind | Name | Status | Capability | Owner | Test evidence | Definition |",
    ]
    lines.append("|---|---|---|---|---|---|---|")
    for kind, name, status, capability, owner, test, definition in items:
        lines.append(f"| {kind} | `{name}` | `{status}` | {capability} | `{owner}` | `{test}` | `{definition}` |")
    lines.extend(["", f"Total rows: {len(items)}", ""])
    return "\n".join(lines)


def main() -> int:
    items = rows()
    if not items:
        print("ERROR: no syntax inventory rows found")
        return 1
    names = [(kind, name) for kind, name, *_ in items]
    if len(names) != len(set(names)):
        print("ERROR: duplicate syntax inventory row")
        return 1
    invalid = [status for _, _, status, *_ in items if status not in STATUSES]
    if invalid:
        print("ERROR: invalid inventory status: " + ", ".join(sorted(set(invalid))))
        return 1
    rendered = render(items)
    if "partial" in rendered or "planned" in rendered:
        print("ERROR: ambiguous inventory status leaked into generated table")
        return 1
    if "--write" in sys.argv:
        OUTPUT.write_text(rendered)
    elif not OUTPUT.exists() or OUTPUT.read_text() != rendered:
        print("ERROR: generated syntax inventory is stale; run with --write")
        return 1
    print(f"VJ syntax inventory: {len(items)} rows; all statuses and owners are explicit.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

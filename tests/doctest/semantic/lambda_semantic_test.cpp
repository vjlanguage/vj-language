/**
 * @file testLambda_semantic.cpp
 * @brief Unit tests for lambda semantic analysis
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 *
 * Tests for lambda expression semantic analysis including:
 * - Capture variable analysis
 * - Parameter type inference
 * - Return type inference
 */

#include "doctest/doctest.h"
#include "vj/semantic_analyzer.hpp"
#include "vj/type_checker.hpp"
#include "vj/semantic/call_candidate.hpp"
#include "vj/checked_function_parameters.hpp"
#include "vj/module.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/arena.hpp"
#include "vj/ast_clone.hpp"
#include "vj/parser/parser_session.hpp"
#include "vj/type.hpp"
extern "C" {
#include "parser/llstar_test_helpers.h"
}

#include <cstdio>
#include <cstring>
#include <filesystem>


// ============================================================================
// Helper Functions
// ============================================================================

static ASTProgram* parse_source(const char* source, Arena* arena) {
    return test_parse_program_llstar(source, arena);
}

// ============================================================================
// Lambda Parsing Tests
// ============================================================================

TEST_CASE("lambda_semantic_parse_lambda_expression_body") {
    Arena arena;
    arena_init(&arena, 8192);

    const char* source = "let f = (x) => x + 1;";
    ASTProgram const* program = parse_source(source, &arena);

    REQUIRE((program) != (nullptr));
    REQUIRE((program->decl_count) == (1));

    ASTDecl const* decl = program->declarations[0];
    REQUIRE((decl->type) == (DECL_VARIABLE));
    REQUIRE((decl->as.var.initializer) != (nullptr));
    REQUIRE((decl->as.var.initializer->type) == (EXPR_LAMBDA));

    ASTLambdaExpr const* lambda = &decl->as.var.initializer->as.lambda;
    REQUIRE((lambda->param_count) == (1));
    REQUIRE(lambda->is_expression);
    REQUIRE((lambda->body_expr) != (nullptr));

    arena_destroy_contents(&arena);
}

TEST_CASE("lambda_semantic_parse_lambda_block_body") {
    Arena arena;
    arena_init(&arena, 8192);

    // Note: VJ parser currently only supports single param lambdas
    // and block bodies with simple params
    const char* source = "let f = () => { return 42; };";
    ASTProgram const* program = parse_source(source, &arena);

    REQUIRE((program) != (nullptr));
    REQUIRE((program->decl_count) == (1));

    ASTDecl const* decl = program->declarations[0];
    REQUIRE((decl->as.var.initializer->type) == (EXPR_LAMBDA));

    ASTLambdaExpr const* lambda = &decl->as.var.initializer->as.lambda;
    REQUIRE((lambda->param_count) == (0));
    REQUIRE_FALSE(lambda->is_expression);
    REQUIRE((lambda->body_block) != (nullptr));

    arena_destroy_contents(&arena);
}

TEST_CASE("lambda_semantic_parse_lambda_with_types") {
    Arena arena;
    arena_init(&arena, 8192);

    // VJ parser supports type annotations like (x: i32) => ...
    const char* source = "let f = (x: i32) => x;";
    ASTProgram const* program = parse_source(source, &arena);

    REQUIRE((program) != (nullptr));

    ASTDecl const* decl = program->declarations[0];
    ASTLambdaExpr const* lambda = &decl->as.var.initializer->as.lambda;

    REQUIRE((lambda->param_count) == (1));

    // Verify type annotation is parsed
    REQUIRE((lambda->params[0].type_name) != (nullptr));
    REQUIRE(strncmp(lambda->params[0].type_name, "i32", 3) == 0);

    arena_destroy_contents(&arena);
}

// ============================================================================
// Capture Analysis Tests
// ============================================================================

TEST_CASE("lambda_semantic_capture_single_variable") {
    Arena arena;
    arena_init(&arena, 8192);

    // Lambda captures 'x' from outer scope
    const char* source =
        "let x = 10;\n"
        "let f = () => x + 1;\n";

    ASTProgram const* program = parse_source(source, &arena);
    REQUIRE((program) != (nullptr));
    REQUIRE((program->decl_count) == (2));

    // Lambda is second declaration
    ASTDecl const* decl = program->declarations[1];
    REQUIRE((decl->as.var.initializer->type) == (EXPR_LAMBDA));

    arena_destroy_contents(&arena);
}

TEST_CASE("lambda_semantic_capture_multiple_variables") {
    Arena arena;
    arena_init(&arena, 8192);

    // Lambda captures 'x' and 'y' from outer scope
    const char* source =
        "let x = 10;\n"
        "let y = 20;\n"
        "let f = () => x + y;\n";

    ASTProgram const* program = parse_source(source, &arena);
    REQUIRE((program) != (nullptr));
    REQUIRE((program->decl_count) == (3));

    arena_destroy_contents(&arena);
}

TEST_CASE("lambda_semantic_no_capture_for_params") {
    Arena arena;
    arena_init(&arena, 8192);

    // 'x' is a parameter, not a capture
    const char* source = "let f = (x) => x + 1;";

    ASTProgram const* program = parse_source(source, &arena);
    REQUIRE((program) != (nullptr));

    arena_destroy_contents(&arena);
}

// ============================================================================
// Type Inference Tests
// ============================================================================

TEST_CASE("lambda_semantic_infer_return_type_from_expression") {
    Arena arena;
    arena_init(&arena, 8192);

    // Return type should be inferred from expression body
    const char* source = "let f = (x: i32) => x + 1;";

    ASTProgram const* program = parse_source(source, &arena);
    REQUIRE((program) != (nullptr));

    arena_destroy_contents(&arena);
}

TEST_CASE("lambda_semantic_infer_return_type_from_block") {
    Arena arena;
    arena_init(&arena, 8192);

    // Return type should be inferred from return statements
    const char* source =
        "let f = (x: i32) => {\n"
        "    if x > 0 {\n"
        "        return x;\n"
        "    }\n"
        "    return 0;\n"
        "};\n";

    ASTProgram const* program = parse_source(source, &arena);
    REQUIRE((program) != (nullptr));

    arena_destroy_contents(&arena);
}

TEST_CASE("lambda_semantic_infer_param_types_from_usage") {
    Arena arena;
    arena_init(&arena, 8192);

    // Parameters without explicit types
    const char* source = "let f = (x, y) => x + y;";

    ASTProgram const* program = parse_source(source, &arena);
    REQUIRE((program) != (nullptr));

    arena_destroy_contents(&arena);
}

// ============================================================================
// Complex Lambda Tests
// ============================================================================

TEST_CASE("lambda_semantic_nested_lambda") {
    Arena arena;
    arena_init(&arena, 8192);

    // Nested lambda with capture
    const char* source =
        "let x = 10;\n"
        "let outer = () => {\n"
        "    let inner = () => x + 1;\n"
        "    return inner;\n"
        "};\n";

    ASTProgram const* program = parse_source(source, &arena);
    REQUIRE((program) != (nullptr));

    arena_destroy_contents(&arena);
}

TEST_CASE("lambda_semantic_lambda_in_function_call") {
    Arena arena;
    arena_init(&arena, 8192);

    // Lambda passed as argument
    const char* source = "let result = map((x) => x * 2);";

    ASTProgram const* program = parse_source(source, &arena);
    REQUIRE((program) != (nullptr));

    arena_destroy_contents(&arena);
}

TEST_CASE("lambda_semantic_lambda_with_mutable_capture") {
    Arena arena;
    arena_init(&arena, 8192);

    // Capturing mutable variable
    const char* source =
        "mut count = 0;\n"
        "let inc = () => { count = count + 1; };\n";

    ASTProgram const* program = parse_source(source, &arena);
    REQUIRE((program) != (nullptr));

    arena_destroy_contents(&arena);
}

// ============================================================================
// Edge Cases
// ============================================================================

TEST_CASE("lambda_semantic_lambda_empty_params") {
    Arena arena;
    arena_init(&arena, 8192);

    // Lambda with no parameters
    const char* source = "let f = () => 42;";

    ASTProgram const* program = parse_source(source, &arena);
    REQUIRE((program) != (nullptr));

    ASTDecl const* decl = program->declarations[0];
    ASTLambdaExpr const* lambda = &decl->as.var.initializer->as.lambda;
    REQUIRE((lambda->param_count) == (0));

    arena_destroy_contents(&arena);
}

// ============================================================================
// First-Class Lambda Tests
// ============================================================================

TEST_CASE("lambda_semantic_lambda_assigned_to_variable") {
    Arena arena;
    arena_init(&arena, 8192);

    // Lambda assigned to variable and called
    const char* source =
        "let double = (x: int) => x * 2;\n"
        "let result = double(5);";

    ASTProgram const* program = parse_source(source, &arena);
    REQUIRE((program) != (nullptr));
    REQUIRE((program->decl_count) == (2));

    // First declaration: lambda assignment
    ASTDecl const* lambda_decl = program->declarations[0];
    REQUIRE((lambda_decl->type) == (DECL_VARIABLE));
    REQUIRE((lambda_decl->as.var.initializer) != (nullptr));
    REQUIRE((lambda_decl->as.var.initializer->type) == (EXPR_LAMBDA));

    // Verify lambda structure
    ASTLambdaExpr const* lambda = &lambda_decl->as.var.initializer->as.lambda;
    REQUIRE((lambda->param_count) == (1));
    REQUIRE((lambda->is_expression) == (true));

    // Second declaration: call result
    ASTDecl const* result_decl = program->declarations[1];
    REQUIRE((result_decl->type) == (DECL_VARIABLE));
    REQUIRE((result_decl->as.var.initializer) != (nullptr));
    REQUIRE((result_decl->as.var.initializer->type) == (EXPR_CALL));

    arena_destroy_contents(&arena);
}

TEST_CASE("lambda_semantic_multi_param_lambda_semantic") {
    Arena arena;
    arena_init(&arena, 8192);

    // Multi-parameter lambda with semantic analysis
    const char* source =
        "let add = (x: int, y: int) => x + y;\n"
        "let sum = add(3, 4);";

    ASTProgram* program = parse_source(source, &arena);
    REQUIRE((program) != (nullptr));
    REQUIRE((program->decl_count) == (2));

    // Setup semantic analyzer
    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, &type_ctx, &arena);
    REQUIRE((analyzer) != (nullptr));

    // Register built-in types
    semantic_register_builtins(analyzer);

    // Run semantic analysis
    bool const success = semantic_analyze(analyzer, program);
    if (!success) semantic_print_errors(analyzer);
    REQUIRE(success);
    REQUIRE_FALSE(analyzer->has_errors);

    semantic_analyzer_destroy(analyzer);
    arena_destroy_contents(&arena);
}

TEST_CASE("lambda_semantic_typed_lambda_params") {
    Arena arena;
    arena_init(&arena, 8192);

    // Lambda with explicitly typed parameters
    const char* source = "let square = (n: int) => n * n;";

    ASTProgram* program = parse_source(source, &arena);
    REQUIRE((program) != (nullptr));

    ASTDecl const* decl = program->declarations[0];
    ASTLambdaExpr const* lambda = &decl->as.var.initializer->as.lambda;
    REQUIRE((lambda->param_count) == (1));
    REQUIRE((lambda->params[0].type_name) != (nullptr));

    // Verify type name is "int"
    REQUIRE((lambda->params[0].type_name_length) == (3));
    REQUIRE(strncmp(lambda->params[0].type_name, "int", 3) == 0);

    // Run semantic analysis to verify type resolution
    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, &type_ctx, &arena);
    REQUIRE((analyzer) != (nullptr));
    semantic_register_builtins(analyzer);

    bool const success = semantic_analyze(analyzer, program);
    if (!success) semantic_print_errors(analyzer);
    REQUIRE(success);
    REQUIRE_FALSE(analyzer->has_errors);

    semantic_analyzer_destroy(analyzer);
    arena_destroy_contents(&arena);
}

TEST_CASE("lambda_semantic_lambda_block_with_return") {
    Arena arena;
    arena_init(&arena, 8192);

    // Lambda with block body and return statement
    const char* source =
        "let max = (a: int, b: int) => {\n"
        "    if (a > b) {\n"
        "        return a;\n"
        "    }\n"
        "    return b;\n"
        "};";

    ASTProgram const* program = parse_source(source, &arena);
    REQUIRE((program) != (nullptr));
    REQUIRE((program->decl_count) == (1));

    ASTDecl const* decl = program->declarations[0];
    ASTLambdaExpr const* lambda = &decl->as.var.initializer->as.lambda;
    REQUIRE((lambda->param_count) == (2));
    REQUIRE((lambda->is_expression) == (false));  // Block body
    REQUIRE((lambda->body_block) != (nullptr));

    arena_destroy_contents(&arena);
}

// ============================================================================
// Lambda Completion Tests - Variable Invocation, Direct Invocation, Inference
// ============================================================================

TEST_CASE("lambda_semantic_lambda_variable_invocation_semantic") {
    Arena arena;
    arena_init(&arena, 8192);

    // Lambda stored in variable, then invoked
    const char* source =
        "let double = (x: int) => x * 2;\n"
        "let result = double(5);";

    ASTProgram* program = parse_source(source, &arena);
    REQUIRE((program) != (nullptr));
    REQUIRE((program->decl_count) == (2));

    // Setup semantic analyzer
    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, &type_ctx, &arena);
    REQUIRE((analyzer) != (nullptr));
    semantic_register_builtins(analyzer);

    bool const success = semantic_analyze(analyzer, program);
    if (!success) semantic_print_errors(analyzer);
    REQUIRE(success);
    REQUIRE_FALSE(analyzer->has_errors);

    // Verify the lambda variable decl has a function type
    ASTDecl const* lambda_decl = program->declarations[0];
    ASTLambdaExpr const* lambda = &lambda_decl->as.var.initializer->as.lambda;
    REQUIRE((lambda->inferred_type) != (nullptr));
    REQUIRE(type_is_function(lambda->inferred_type));

    // Verify the call was accepted
    ASTDecl const* call_decl = program->declarations[1];
    REQUIRE((call_decl->as.var.initializer->type) == (EXPR_CALL));

    semantic_analyzer_destroy(analyzer);
    arena_destroy_contents(&arena);
}

TEST_CASE("lambda_semantic_direct_lambda_invocation_parse") {
    Arena arena;
    arena_init(&arena, 8192);

    // Direct lambda invocation with grouping: ((x: int) => x * 2)(5)
    const char* source = "let result = ((x: int) => x * 2)(5);";

    ASTProgram const* program = parse_source(source, &arena);
    REQUIRE((program) != (nullptr));
    REQUIRE((program->decl_count) == (1));

    ASTDecl const* decl = program->declarations[0];
    REQUIRE((decl->type) == (DECL_VARIABLE));
    REQUIRE((decl->as.var.initializer) != (nullptr));
    REQUIRE((decl->as.var.initializer->type) == (EXPR_CALL));

    // The callee should be EXPR_GROUPING wrapping EXPR_LAMBDA
    ASTExpr const* callee = decl->as.var.initializer->as.call.callee;
    REQUIRE((callee->type) == (EXPR_GROUPING));
    REQUIRE((callee->as.grouping.expr->type) == (EXPR_LAMBDA));

    // The lambda param should be (x: int)
    ASTLambdaExpr const* lambda = &callee->as.grouping.expr->as.lambda;
    REQUIRE((lambda->param_count) == (1));
    REQUIRE(lambda->is_expression);

    // Should have 1 argument: 5
    REQUIRE((decl->as.var.initializer->as.call.arg_count) == (1));

    arena_destroy_contents(&arena);
}

TEST_CASE("lambda_semantic_direct_lambda_invocation_semantic") {
    Arena arena;
    arena_init(&arena, 8192);

    // Direct lambda invocation: ((x: int) => x * 2)(5) with semantic analysis
    const char* source = "let result = ((x: int) => x * 2)(5);";

    ASTProgram* program = parse_source(source, &arena);
    REQUIRE((program) != (nullptr));

    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, &type_ctx, &arena);
    REQUIRE((analyzer) != (nullptr));
    semantic_register_builtins(analyzer);

    bool const success = semantic_analyze(analyzer, program);
    if (!success) semantic_print_errors(analyzer);
    REQUIRE(success);
    REQUIRE_FALSE(analyzer->has_errors);

    // Verify the lambda inside grouping got its type inferred
    ASTDecl const* decl = program->declarations[0];
    ASTExpr const* callee = decl->as.var.initializer->as.call.callee;
    ASTLambdaExpr const* lambda = &callee->as.grouping.expr->as.lambda;
    REQUIRE((lambda->inferred_type) != (nullptr));
    REQUIRE(type_is_function(lambda->inferred_type));

    semantic_analyzer_destroy(analyzer);
    arena_destroy_contents(&arena);
}

TEST_CASE("lambda_semantic_lambda_no_type_annotation_variable") {
    Arena arena;
    arena_init(&arena, 8192);

    // Lambda without type annotations stored in variable
    const char* source =
        "let negate = (x) => 0 - x;\n";

    ASTProgram* program = parse_source(source, &arena);
    REQUIRE((program) != (nullptr));

    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, &type_ctx, &arena);
    REQUIRE((analyzer) != (nullptr));
    semantic_register_builtins(analyzer);

    bool const success = semantic_analyze(analyzer, program);
    // Should not crash - may or may not succeed depending on inference
    (void)success;

    semantic_analyzer_destroy(analyzer);
    arena_destroy_contents(&arena);
}

static bool lambda_program_matches_result(const char* source, bool expected) {
    Arena arena;
    arena_init(&arena, 16384);
    ASTProgram* program = parse_source(source, &arena);
    if (!program) {
        arena_destroy_contents(&arena);
        return false;
    }
    TypeContext types;
    type_context_init(&types, &arena);
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, &types, &arena);
    if (!analyzer) {
        arena_destroy_contents(&arena);
        return false;
    }
    semantic_register_builtins(analyzer);
    bool const actual = semantic_analyze(analyzer, program);
    if (actual != expected) semantic_print_errors(analyzer);
    semantic_analyzer_destroy(analyzer);
    arena_destroy_contents(&arena);
    return actual == expected;
}

TEST_CASE("lambda_semantic_uncalled_lambda_expression_is_checked") {
    REQUIRE_UNARY(lambda_program_matches_result(
        "func requireInt(value: int) -> int { return value; }\n"
        "func unused() -> int { let callback = (value: int) => requireInt(\"wrong\"); return 0; }\n"
        "func main() -> int { return 42; }\n", false));
}

TEST_CASE("lambda_semantic_uncalled_lambda_block_is_checked") {
    REQUIRE_UNARY(lambda_program_matches_result(
        "func requireInt(value: int) -> int { return value; }\n"
        "func unused() -> int { let callback = (value: int) => { return requireInt(\"wrong\"); }; return 0; }\n"
        "func main() -> int { return 42; }\n", false));
}

TEST_CASE("lambda_semantic_contextual_lambda_parameter_is_preserved") {
    REQUIRE_UNARY(lambda_program_matches_result(
        "func apply(callback: func(int) -> int) -> int { return callback(41); }\n"
        "func main() -> int { return apply((value) => value + 1); }\n", true));
}

TEST_CASE("lambda_semantic_overload_selection_checks_all_candidates") {
    REQUIRE_UNARY(lambda_program_matches_result(
        "func choose(value: int) -> int { return value; }\n"
        "func choose(value: string) -> string { return value; }\n"
        "func main() -> string { return choose(\"text\"); }\n", true) &&
        lambda_program_matches_result(
        "func choose(value: string) -> string { return value; }\n"
        "func choose(value: int) -> int { return value; }\n"
        "func main() -> string { return choose(\"text\"); }\n", true));
}

TEST_CASE("lambda_semantic_overload_selection_infers_generic_candidate") {
    REQUIRE_UNARY(lambda_program_matches_result(
        "func choose<T>(value: T) -> T { return value; }\n"
        "func choose(value: string) -> string { return value; }\n"
        "func main() -> int { return choose(1); }\n", true));
}

TEST_CASE("lambda_semantic_overload_selection_preserves_callback_context") {
    REQUIRE_UNARY(lambda_program_matches_result(
        "func consume(callback: func(int) -> int, marker: int) -> int { return 0; }\n"
        "func consume(callback: func(string) -> int, marker: string) -> int { return 0; }\n"
        "func main() -> int { return consume((value) => value + 1, 1); }\n", true));
}

TEST_CASE("lambda_semantic_overload_selection_commits_inferred_callback_context") {
    REQUIRE_UNARY(lambda_program_matches_result(
        "func consume<T>(callback: func(T) -> int, value: T) -> int { return 0; }\n"
        "func consume(callback: func(string) -> int, value: string) -> string { return value; }\n"
        "func main() -> int { return consume((value) => value + 1, 1); }\n", true));
}

TEST_CASE("lambda_semantic_overload_selection_preserves_array_context") {
    REQUIRE_UNARY(lambda_program_matches_result(
        "func consume(values: [int], marker: int) -> int { return 0; }\n"
        "func consume(values: [string], marker: string) -> string { return marker; }\n"
        "func main() -> int { return consume([], 1); }\n", true));
}

TEST_CASE("lambda_semantic_overload_selection_uses_callback_annotations") {
    REQUIRE_UNARY(lambda_program_matches_result(
        "func consume(callback: func(int) -> int) -> int { return 0; }\n"
        "func consume(callback: func(string) -> int) -> string { return \"text\"; }\n"
        "func main() -> int { return consume((value: int) => value); }\n", true));
}

TEST_CASE("lambda_semantic_overload_selection_accepts_contextual_array_as_any") {
    REQUIRE_UNARY(lambda_program_matches_result(
        "func consume(value: any, marker: int) -> int { return 0; }\n"
        "func consume(value: string, marker: string) -> string { return marker; }\n"
        "func main() -> int { return consume([], 1); }\n", true));
}

TEST_CASE("lambda_semantic_nested_lambda_return_preserves_outer_return") {
    REQUIRE_UNARY(lambda_program_matches_result(
        "func main() -> int { let callback = () => { return \"text\"; }; return 42; }\n", true));
}

TEST_CASE("lambda_semantic_lambda_break_cannot_target_outer_loop") {
    Arena arena;
    arena_init(&arena, 8192);
    auto* parser = vj::parser::ParserSession::create(
        "func main() -> int { while true { let callback = () => { break; }; break; } return 42; }\n",
        &arena);
    REQUIRE(parser != nullptr);
    REQUIRE(parser->parse_program() != nullptr);
    CHECK(parser->has_errors());
    vj::parser::ParserSession::destroy(parser);
    arena_destroy_contents(&arena);
}

static bool preinferred_lambda_is_rejected(const char* source, TypeErrorCode code) {
    Arena arena;
    arena_init(&arena, 8192);
    ASTProgram* program = parse_source(source, &arena);
    if (!program || program->decl_count != 1 ||
        program->declarations[0]->type != DECL_VARIABLE) {
        arena_destroy_contents(&arena);
        return false;
    }
    ASTExpr* lambda = program->declarations[0]->as.var.initializer;
    TypeContext types;
    type_context_init(&types, &arena);
    lambda->as.lambda.inferred_type = type_function(&types, nullptr, 0,
                                                   type_int(&types), false);
    TypeChecker checker;
    if (!type_checker_init(&checker, &types, nullptr, &arena)) {
        arena_destroy_contents(&arena);
        return false;
    }
    type_check_lambda(&checker, lambda);
    bool found = false;
    for (size_t i = 0; i < type_checker_error_count(&checker); ++i) {
        TypeError const* error = type_checker_get_error(&checker, i);
        found |= error && error->code == code;
    }
    bool const restored = !checker.current_function && !checker.current_loop;
    type_checker_destroy(&checker);
    arena_destroy_contents(&arena);
    return found && restored;
}

TEST_CASE("lambda_semantic_preinferred_lambda_requires_return") {
    REQUIRE(preinferred_lambda_is_rejected("let callback = () => { let value = 1; };",
                                           TYPE_ERR_MISSING_RETURN));
}

TEST_CASE("lambda_semantic_preinferred_lambda_checks_expression_return") {
    REQUIRE(preinferred_lambda_is_rejected("let callback = () => \"wrong\";",
                                           TYPE_ERR_RETURN_TYPE));
}

TEST_CASE("lambda_semantic_preinferred_lambda_checks_block_return") {
    REQUIRE(preinferred_lambda_is_rejected("let callback = () => { return \"wrong\"; };",
                                           TYPE_ERR_RETURN_TYPE));
}

TEST_CASE("lambda_semantic_checked_parameter_identity_matches_body_and_clone_clears_it") {
    Arena arena;
    arena_init(&arena, 8192);
    ASTProgram* program = parse_source("let result = (value: int) => value;", &arena);
    REQUIRE(program);
    ASTExpr* expr = program->declarations[0]->as.var.initializer;
    REQUIRE_UNARY(expr && expr->type == EXPR_LAMBDA);
    TypeContext types{};
    REQUIRE(type_context_init(&types, &arena));
    SymbolTable* symbols = symbol_table_create();
    REQUIRE(symbols);
    TypeChecker checker{};
    REQUIRE(type_checker_init(&checker, &types, symbols, &arena));
    REQUIRE(!type_is_error(type_check_lambda(&checker, expr)));
    ASTLambdaExpr& lambda = expr->as.lambda;
    REQUIRE(lambda.params[0].checked_binding);
    REQUIRE(lambda.checked_scope);
    REQUIRE(lambda.params[0].checked_binding->declaring_scope == lambda.checked_scope);
    REQUIRE(lambda.checked_scope->parent == symbols->global_scope);
    REQUIRE(symbols->current_scope == symbols->global_scope);
    ASTExpr* cloned_expr = ast_clone_expr(&arena, expr, ASTCloneFlags::AST_CLONE_DEFAULT);
    REQUIRE_UNARY(cloned_expr && cloned_expr->as.lambda.checked_scope == nullptr);
    Scope* first_scope = lambda.checked_scope;
    REQUIRE(!type_is_error(type_check_lambda(&checker, cloned_expr)));
    REQUIRE(cloned_expr->as.lambda.checked_scope != first_scope);
    REQUIRE(cloned_expr->as.lambda.params[0].checked_binding->declaring_scope ==
           cloned_expr->as.lambda.checked_scope);
    REQUIRE(lambda.body_expr->as.identifier.checked_binding == lambda.params[0].checked_binding);
    ASTParam* clone = ast_clone_params(&arena, lambda.params, lambda.param_count, ASTCloneFlags::AST_CLONE_DEFAULT);
    REQUIRE_UNARY(clone && clone[0].checked_binding == nullptr);
    checker.symbols = nullptr;
    (void)type_check_lambda(&checker, expr);
    REQUIRE(lambda.params[0].checked_binding == nullptr);
    REQUIRE(lambda.checked_scope == nullptr);
    type_checker_destroy(&checker);
    symbol_table_destroy(symbols);
    arena_destroy_contents(&arena);
}

TEST_CASE("lambda_semantic_semantic_capture_keeps_original_declaration") {
    Arena arena;
    arena_init(&arena, 8192);
    ASTProgram* program = parse_source("let result = () => value + (() => value)();", &arena);
    REQUIRE(program);
    ASTExpr* expr = program->declarations[0]->as.var.initializer;
    REQUIRE_UNARY(expr && expr->type == EXPR_LAMBDA);
    TypeContext types{};
    REQUIRE(type_context_init(&types, &arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, &types, &arena);
    REQUIRE(analyzer);
    Symbol* original = symbol_table_define(analyzer->symbol_table, "value",
                                           SYMBOL_VARIABLE, SYMBOL_FLAG_MUTABLE, {});
    REQUIRE(original);
    symbol_set_type(original, type_int(&types));
    symbol_mark_initialized(original);
    REQUIRE(!type_is_error(semantic_analyze_lambda(analyzer, expr, nullptr)));
    ASTExpr* body = expr->as.lambda.body_expr;
    REQUIRE_UNARY(body && body->type == EXPR_BINARY);
    REQUIRE(body->as.binary.left->as.identifier.checked_binding == original);
    Scope* lambda_scope = analyzer->symbol_table->global_scope->children;
    REQUIRE(lambda_scope);
    REQUIRE(symbol_table_lookup_in_scope(lambda_scope, "value") == nullptr);
    REQUIRE(symbol_table_lookup(analyzer->symbol_table, "value") == original);
    TypeChecker checker{};
    REQUIRE(type_checker_init(&checker, &types, analyzer->symbol_table, &arena));
    REQUIRE(!type_is_error(type_check_lambda(&checker, expr)));
    REQUIRE((type_checker_error_count(&checker)) == (0));
    REQUIRE(body->as.binary.left->as.identifier.checked_binding == original);
    type_checker_destroy(&checker);
    semantic_analyzer_destroy(analyzer);
    arena_destroy_contents(&arena);
}

TEST_CASE("lambda_semantic_checked_nested_lambda_retains_outer_binding_identity") {
    Arena arena;
    arena_init(&arena, 8192);
    ASTProgram* program = parse_source(
        "let result = (value: int) => (middle: int) => (inner: int) => value;", &arena);
    REQUIRE(program);
    ASTExpr* outer = program->declarations[0]->as.var.initializer;
    REQUIRE_UNARY(outer && outer->type == EXPR_LAMBDA);
    TypeContext types{};
    REQUIRE(type_context_init(&types, &arena));
    SymbolTable* symbols = symbol_table_create();
    REQUIRE(symbols);
    TypeChecker checker{};
    REQUIRE(type_checker_init(&checker, &types, symbols, &arena));
    REQUIRE(!type_is_error(type_check_lambda(&checker, outer)));
    REQUIRE((type_checker_error_count(&checker)) == (0));
    ASTExpr* middle = outer->as.lambda.body_expr;
    REQUIRE_UNARY(middle && middle->type == EXPR_LAMBDA);
    ASTExpr* inner = middle->as.lambda.body_expr;
    REQUIRE_UNARY(inner && inner->type == EXPR_LAMBDA);
    REQUIRE_UNARY(outer->as.lambda.checked_scope && middle->as.lambda.checked_scope &&
           inner->as.lambda.checked_scope);
    REQUIRE_UNARY(inner->as.lambda.body_expr &&
           inner->as.lambda.body_expr->type == EXPR_IDENTIFIER);
    REQUIRE(outer->as.lambda.params[0].checked_binding);
    REQUIRE(middle->as.lambda.checked_scope->parent == outer->as.lambda.checked_scope);
    REQUIRE(inner->as.lambda.checked_scope->parent == middle->as.lambda.checked_scope);
    REQUIRE(inner->as.lambda.body_expr->as.identifier.checked_binding ==
            outer->as.lambda.params[0].checked_binding);
    REQUIRE(outer->as.lambda.params[0].checked_binding->declaring_scope ==
            outer->as.lambda.checked_scope);
    REQUIRE(symbols->current_scope == symbols->global_scope);
    type_checker_destroy(&checker);
    symbol_table_destroy(symbols);
    arena_destroy_contents(&arena);
}

TEST_CASE("lambda_semantic_checked_identifier_binding_is_published_and_invalidated") {
    Arena arena;
    arena_init(&arena, 8192);
    ASTProgram* program = parse_source("let result = value;", &arena);
    REQUIRE(program);
    ASTExpr* identifier = program->declarations[0]->as.var.initializer;
    REQUIRE_UNARY(identifier && identifier->type == EXPR_IDENTIFIER);
    TypeContext types{};
    REQUIRE(type_context_init(&types, &arena));
    SymbolTable* symbols = symbol_table_create();
    SymbolTable* empty = symbol_table_create();
    REQUIRE_UNARY(symbols && empty);
    Symbol* owner = symbol_table_define(symbols, "value", SYMBOL_VARIABLE, 0, {});
    REQUIRE(owner);
    symbol_set_type(owner, type_int(&types));
    symbol_mark_initialized(owner);
    TypeChecker checker{};
    REQUIRE(type_checker_init(&checker, &types, symbols, &arena));
    REQUIRE(!type_is_error(type_check_identifier(&checker, identifier)));
    REQUIRE(identifier->as.identifier.checked_binding == owner);
    checker.symbols = empty;
    REQUIRE(type_is_error(type_check_identifier(&checker, identifier)));
    REQUIRE(identifier->as.identifier.checked_binding == nullptr);
    type_checker_destroy(&checker);
    symbol_table_destroy(empty);
    symbol_table_destroy(symbols);
    arena_destroy_contents(&arena);
}

TEST_CASE("lambda_semantic_checked_call_signature_is_published_and_invalidated") {
    Arena arena;
    arena_init(&arena, 8192);
    ASTProgram* program = parse_source(
        "let result = ((value: int) => value)(1);", &arena);
    ASTProgram* invalid = parse_source(
        "let result = ((value: int) => value)(\"wrong\");", &arena);
    REQUIRE_UNARY(program && invalid);
    ASTExpr* call = program->declarations[0]->as.var.initializer;
    REQUIRE_UNARY(call && call->type == EXPR_CALL);
    TypeContext types{};
    REQUIRE(type_context_init(&types, &arena));
    SymbolTable* symbols = symbol_table_create();
    REQUIRE_UNARY(symbols != nullptr);
    TypeChecker checker{};
    REQUIRE(type_checker_init(&checker, &types, symbols, &arena));
    Type* result = type_check_call(&checker, call);
    if (!result || type_is_error(result)) {
        for (size_t i = 0; i < type_checker_error_count(&checker); ++i) {
            TypeError const* error = type_checker_get_error(&checker, i);
            if (error) std::fprintf(stderr, "type checker error: %s\n", error->message);
        }
    }
    REQUIRE_UNARY(result && !type_is_error(result));
    REQUIRE((type_checker_error_count(&checker)) == (0));
    REQUIRE(call->as.call.checked_signature);
    REQUIRE((type_function_param_count(call->as.call.checked_signature)) == (1));
    REQUIRE((call->as.call.checked_receiver_parameter_count) == (0));

    call->as.call.arguments[0] =
        invalid->declarations[0]->as.var.initializer->as.call.arguments[0];
    (void)type_check_call(&checker, call);
    REQUIRE(type_checker_error_count(&checker) > 0);
    REQUIRE(call->as.call.checked_signature == nullptr);
    REQUIRE((call->as.call.checked_receiver_parameter_count) == (0));
    type_checker_destroy(&checker);
    symbol_table_destroy(symbols);
    arena_destroy_contents(&arena);
}

TEST_CASE("lambda_semantic_candidate_probe_infers_generic_without_diagnostics") {
    Arena arena;
    arena_init(&arena, 8192);
    TypeContext types{};
    REQUIRE(type_context_init(&types, &arena));
    TypeChecker checker{};
    REQUIRE(type_checker_init(&checker, &types, nullptr, &arena));
    Type* variable = type_var_new(&types, "T");
    TypeParam parameter{};
    parameter.name = "T";
    parameter.name_length = 1;
    Type* params[] = {variable};
    Type* signature = type_function_generic(&types, &parameter, 1, params, 1, variable, false);
    REQUIRE(vj::semantic::bind_function_parameter_variables(types, *signature, {&variable, 1}));
    vj::semantic::CallCandidateArgument arguments[] = {{.type = type_int(&types), .contextual_callable = false, .callable_arity = 0, .array_literal = false, .array_spread = false, .elements = {}}};
    auto inferred = vj::semantic::probe_call_candidate(&checker, signature, arguments);
    REQUIRE(inferred.status == vj::semantic::CallCandidateStatus::Applicable);
    REQUIRE(type_equal(type_function_param(inferred.signature, 0), type_int(&types)));
    REQUIRE(type_equal(type_function_return(inferred.signature), type_int(&types)));
    Type* explicit_types[] = {type_string(&types)};
    auto rejected = vj::semantic::probe_call_candidate(&checker, signature, arguments, explicit_types);
    REQUIRE(rejected.status == vj::semantic::CallCandidateStatus::Inapplicable);
    REQUIRE((type_checker_error_count(&checker)) == (0));
    REQUIRE(type_equal(type_function_param(signature, 0), variable));
    type_checker_destroy(&checker);
    arena_destroy_contents(&arena);
}

TEST_CASE("lambda_semantic_candidate_probe_instantiates_dependent_parameters") {
    Arena arena;
    arena_init(&arena, 8192);
    TypeContext types{};
    REQUIRE(type_context_init(&types, &arena));
    TypeChecker checker{};
    REQUIRE(type_checker_init(&checker, &types, nullptr, &arena));
    Type* variables[] = {type_var_new(&types, "A"), type_var_new(&types, "B")};
    TypeParam parameters[2]{};
    parameters[0].name = "A"; parameters[0].name_length = 1;
    parameters[1].name = "B"; parameters[1].name_length = 1;
    parameters[1].constraint = variables[0];
    Type* values[] = {variables[1]};
    auto* signature = type_function_generic(&types, parameters, 2, values, 1, variables[1], false);
    REQUIRE(vj::semantic::bind_function_parameter_variables(types, *signature, variables));
    vj::semantic::CallCandidateArgument text[] = {{.type = type_string(&types), .contextual_callable = false, .callable_arity = 0, .array_literal = false, .array_spread = false, .elements = {}}};
    Type* valid[] = {type_string(&types), type_string(&types)};
    Type* invalid[] = {type_int(&types), type_string(&types)};
    REQUIRE(vj::semantic::probe_call_candidate(&checker, signature, text, valid).status ==
           vj::semantic::CallCandidateStatus::Applicable);
    REQUIRE(vj::semantic::probe_call_candidate(&checker, signature, text, invalid).status ==
           vj::semantic::CallCandidateStatus::Inapplicable);
    REQUIRE(signature->as.function.type_params[1].constraint == variables[0]);

    parameters[1].constraint = nullptr;
    parameters[1].default_type = variables[0];
    auto* defaults = type_function_generic(&types, parameters, 2, nullptr, 0, variables[1], false);
    REQUIRE(vj::semantic::bind_function_parameter_variables(types, *defaults, variables));
    Type* explicit_first[] = {type_string(&types)};
    auto completed = vj::semantic::probe_call_candidate(&checker, defaults, {}, explicit_first);
    REQUIRE(completed.status == vj::semantic::CallCandidateStatus::Applicable);
    REQUIRE(type_equal(type_function_return(completed.signature), type_string(&types)));
    REQUIRE(completed.generic_argument_count == 2);
    REQUIRE(type_equal(completed.generic_arguments[1], type_string(&types)));
    REQUIRE(defaults->as.function.type_params[1].default_type == variables[0]);

    // A caller variable with the same spelling retains its separate owner.
    Type* caller = type_var_new(&types, "A");
    Type* caller_argument[] = {caller};
    completed = vj::semantic::probe_call_candidate(&checker, defaults, {}, caller_argument);
    REQUIRE(completed.status == vj::semantic::CallCandidateStatus::Applicable);
    REQUIRE(type_function_return(completed.signature) == caller);

    parameters[0].default_type = variables[1];
    auto* cyclic = type_function_generic(&types, parameters, 2, nullptr, 0, variables[1], false);
    REQUIRE(vj::semantic::bind_function_parameter_variables(types, *cyclic, variables));
    REQUIRE(vj::semantic::probe_call_candidate(&checker, cyclic, {}).status ==
           vj::semantic::CallCandidateStatus::Inapplicable);
    parameters[0].default_type = nullptr;
    parameters[1].default_type = nullptr;
    parameters[1].constraint = type_error(&types);
    auto* erroneous = type_function_generic(&types, parameters, 2, values, 1, variables[1], false);
    REQUIRE(vj::semantic::bind_function_parameter_variables(types, *erroneous, variables));
    REQUIRE(vj::semantic::probe_call_candidate(&checker, erroneous, text, valid).status ==
           vj::semantic::CallCandidateStatus::Inapplicable);
    REQUIRE(!type_satisfies_constraint(&types, type_int(&types), type_error(&types)));
    REQUIRE((type_checker_error_count(&checker)) == (0));
    type_checker_destroy(&checker);
    arena_destroy_contents(&arena);
}

TEST_CASE("lambda_semantic_candidate_probe_preserves_contextual_callback") {
    Arena arena;
    arena_init(&arena, 8192);
    TypeContext types{};
    REQUIRE(type_context_init(&types, &arena));
    TypeChecker checker{};
    REQUIRE(type_checker_init(&checker, &types, nullptr, &arena));
    Type* callback_params[] = {type_int(&types)};
    Type* callback = type_function(&types, callback_params, 1, type_int(&types), false);
    Type* params[] = {callback, type_int(&types)};
    Type* signature = type_function(&types, params, 2, type_int(&types), false);
    vj::semantic::CallCandidateArgument arguments[] = {
        {.type = nullptr, .contextual_callable = true, .callable_arity = 1, .array_literal = false, .array_spread = false, .elements = {}}, {.type = type_int(&types), .contextual_callable = false, .callable_arity = 0, .array_literal = false, .array_spread = false, .elements = {}}};
    auto candidate = vj::semantic::probe_call_candidate(&checker, signature, arguments);
    REQUIRE(candidate.status == vj::semantic::CallCandidateStatus::Applicable);
    arguments[0].callable_arity = 2;
    candidate = vj::semantic::probe_call_candidate(&checker, signature, arguments);
    REQUIRE(candidate.status == vj::semantic::CallCandidateStatus::Inapplicable);
    Type* unconstrained = type_function(&types, nullptr, 0, type_int(&types), true);
    candidate = vj::semantic::probe_call_candidate(&checker, unconstrained, arguments);
    REQUIRE(candidate.status == vj::semantic::CallCandidateStatus::Applicable);
    REQUIRE((type_checker_error_count(&checker)) == (0));
    type_checker_destroy(&checker);
    arena_destroy_contents(&arena);
}

// ============================================================================
// Main Test Runner
// ============================================================================

TEST_CASE("lambda_semantic_candidate_selection_keeps_ambiguity_and_context") {
    using namespace vj::semantic;
    CallCandidateResult candidates[] = {
        {CallCandidateStatus::Applicable, nullptr, 10},
        {CallCandidateStatus::Applicable, nullptr, 10},
        {CallCandidateStatus::Applicable, nullptr, 10}};
    REQUIRE(select_call_candidate(candidates).status == CallSelectionStatus::Ambiguous);
    candidates[2].conversion_cost = 0;
    auto selected = select_call_candidate(candidates);
    REQUIRE(selected.status == CallSelectionStatus::Selected);
    REQUIRE((selected.index) == (2));
    for (size_t best = 0; best < 3; ++best) {
        for (size_t i = 0; i < 3; ++i) candidates[i].conversion_cost = i == best ? 0 : 10;
        selected = select_call_candidate(candidates);
        REQUIRE(selected.status == CallSelectionStatus::Selected);
        REQUIRE((selected.index) == (best));
    }
    candidates[0].status = CallCandidateStatus::NeedsContext;
    REQUIRE(select_call_candidate(candidates).status == CallSelectionStatus::NeedsContext);
    candidates[1].status = CallCandidateStatus::AllocationFailure;
    REQUIRE(select_call_candidate(candidates).status == CallSelectionStatus::AllocationFailure);
    for (auto& candidate : candidates) candidate.status = CallCandidateStatus::Inapplicable;
    REQUIRE(select_call_candidate(candidates).status == CallSelectionStatus::NoMatch);
    REQUIRE(select_call_candidate({}).status == CallSelectionStatus::NoMatch);
}

TEST_CASE("lambda_semantic_borrowed_loader_outlives_analyzer") {
    Arena arena;
    arena_init(&arena, 8192);
    TypeContext types{};
    REQUIRE(type_context_init(&types, &arena));
    VJModuleResolverConfig config{};
    config.std_lib_path = "engine/vj/cpp/std";
    VJModuleLoader* loader = module_loader_create(&arena, &config);
    REQUIRE(loader != nullptr);
    REQUIRE(std::filesystem::path(loader->config.std_lib_path).is_absolute());
    VJModule* module = module_create(&arena, "retained", 8, "/session/retained.vj", 20);
    REQUIRE(module != nullptr);
    module->resolved_path = const_cast<char*>("/session/retained.vj");
    module->resolved_path_length = strlen(module->resolved_path);
    module_cache_add(loader->cache, module);
    REQUIRE(module_cache_get(loader->cache, module->resolved_path) == module);
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, &types, &arena, loader);
    REQUIRE(analyzer != nullptr);
    REQUIRE(analyzer->module_loader == loader);
    REQUIRE(!analyzer->owns_module_loader);
    REQUIRE(analyzer->canonical_stdlib_path == loader->config.std_lib_path);
    semantic_analyzer_destroy(analyzer);
    REQUIRE(module_cache_get(loader->cache, "/session/retained.vj") == module);
    module_loader_free(loader);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

TEST_CASE("lambda_semantic_loader_owns_resolver_configuration") {
    Arena arena;
    arena_init(&arena, 8192);
    char project[] = "/session/project";
    char search[] = "/session/packages";
    const char* paths[] = {search};
    VJModuleResolverConfig config{};
    config.project_root = project;
    config.search_paths = paths;
    config.search_path_count = 1;
    VJModuleLoader* loader = module_loader_create(&arena, &config);
    REQUIRE(loader != nullptr);
    REQUIRE(loader->config.project_root != project);
    REQUIRE(loader->config.search_paths != paths);
    REQUIRE(loader->config.search_paths[0] != search);
    memset(project, 'x', sizeof(project) - 1);
    memset(search, 'y', sizeof(search) - 1);
    paths[0] = nullptr;
    REQUIRE(strcmp(loader->config.project_root, "/session/project") == 0);
    REQUIRE(strcmp(loader->config.search_paths[0], "/session/packages") == 0);
    module_loader_free(loader);
    arena_destroy_contents(&arena);
}

TEST_CASE("lambda_semantic_standalone_analyzer_owns_loader") {
    Arena arena;
    arena_init(&arena, 8192);
    TypeContext types{};
    REQUIRE(type_context_init(&types, &arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, &types, &arena);
    REQUIRE(analyzer != nullptr);
    REQUIRE(analyzer->module_loader != nullptr);
    REQUIRE(analyzer->owns_module_loader);
    semantic_analyzer_destroy(analyzer);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

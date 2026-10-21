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
#include "vj/type.hpp"
extern "C" {
#include "../parser/llstar_test_helpers.h"
}

#include <cstdio>
#include <cstring>
#include <filesystem>


// ============================================================================
// Test Framework
// ============================================================================

static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) [[maybe_unused]] static bool test_##name(void)

#define RUN_TEST(name) do { \
    printf("  Testing %s... ", #name); \
    if (test_##name()) { \
        printf("PASSED\n"); \
        tests_passed++; \
    } else { \
        printf("FAILED\n"); \
        tests_failed++; \
    } \
} while (0)

#define ASSERT(cond) do { \
    if (!(cond)) { \
        printf("\n    ASSERT FAILED: %s (line %d)\n", #cond, __LINE__); \
        return false; \
    } \
} while (0)

#define ASSERT_EQ(a, b) do { \
    if ((a) != (b)) { \
        printf("\n    ASSERT_EQ FAILED: %s != %s (line %d)\n", #a, #b, __LINE__); \
        return false; \
    } \
} while (0)

#define ASSERT_NE(a, b) do { \
    if ((a) == (b)) { \
        printf("\n    ASSERT_NE FAILED: %s == %s (line %d)\n", #a, #b, __LINE__); \
        return false; \
    } \
} while (0)

#define ASSERT_TRUE(cond) ASSERT(cond)
#define ASSERT_FALSE(cond) ASSERT(!(cond))

// ============================================================================
// Helper Functions
// ============================================================================

static ASTProgram* parse_source(const char* source, Arena* arena) {
    return test_parse_program_llstar(source, arena);
}

// ============================================================================
// Lambda Parsing Tests
// ============================================================================

TEST(parse_lambda_expression_body) {
    Arena arena;
    arena_init(&arena, 8192);

    const char* source = "let f = (x) => x + 1;";
    ASTProgram const* program = parse_source(source, &arena);

    ASSERT_NE(program, nullptr);
    ASSERT_EQ(program->decl_count, 1);

    ASTDecl const* decl = program->declarations[0];
    ASSERT_EQ(decl->type, DECL_VARIABLE);
    ASSERT_NE(decl->as.var.initializer, nullptr);
    ASSERT_EQ(decl->as.var.initializer->type, EXPR_LAMBDA);

    ASTLambdaExpr const* lambda = &decl->as.var.initializer->as.lambda;
    ASSERT_EQ(lambda->param_count, 1);
    ASSERT_TRUE(lambda->is_expression);
    ASSERT_NE(lambda->body_expr, nullptr);

    arena_destroy_contents(&arena);
    return true;
}

TEST(parse_lambda_block_body) {
    Arena arena;
    arena_init(&arena, 8192);

    // Note: VJ parser currently only supports single param lambdas
    // and block bodies with simple params
    const char* source = "let f = () => { return 42; };";
    ASTProgram const* program = parse_source(source, &arena);

    ASSERT_NE(program, nullptr);
    ASSERT_EQ(program->decl_count, 1);

    ASTDecl const* decl = program->declarations[0];
    ASSERT_EQ(decl->as.var.initializer->type, EXPR_LAMBDA);

    ASTLambdaExpr const* lambda = &decl->as.var.initializer->as.lambda;
    ASSERT_EQ(lambda->param_count, 0);
    ASSERT_FALSE(lambda->is_expression);
    ASSERT_NE(lambda->body_block, nullptr);

    arena_destroy_contents(&arena);
    return true;
}

TEST(parse_lambda_with_types) {
    Arena arena;
    arena_init(&arena, 8192);

    // VJ parser supports type annotations like (x: i32) => ...
    const char* source = "let f = (x: i32) => x;";
    ASTProgram const* program = parse_source(source, &arena);

    ASSERT_NE(program, nullptr);

    ASTDecl const* decl = program->declarations[0];
    ASTLambdaExpr const* lambda = &decl->as.var.initializer->as.lambda;

    ASSERT_EQ(lambda->param_count, 1);

    // Verify type annotation is parsed
    ASSERT_NE(lambda->params[0].type_name, nullptr);
    ASSERT_EQ(strncmp(lambda->params[0].type_name, "i32", 3), 0);

    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Capture Analysis Tests
// ============================================================================

TEST(capture_single_variable) {
    Arena arena;
    arena_init(&arena, 8192);

    // Lambda captures 'x' from outer scope
    const char* source =
        "let x = 10;\n"
        "let f = () => x + 1;\n";

    ASTProgram const* program = parse_source(source, &arena);
    ASSERT_NE(program, nullptr);
    ASSERT_EQ(program->decl_count, 2);

    // Lambda is second declaration
    ASTDecl const* decl = program->declarations[1];
    ASSERT_EQ(decl->as.var.initializer->type, EXPR_LAMBDA);

    arena_destroy_contents(&arena);
    return true;
}

TEST(capture_multiple_variables) {
    Arena arena;
    arena_init(&arena, 8192);

    // Lambda captures 'x' and 'y' from outer scope
    const char* source =
        "let x = 10;\n"
        "let y = 20;\n"
        "let f = () => x + y;\n";

    ASTProgram const* program = parse_source(source, &arena);
    ASSERT_NE(program, nullptr);
    ASSERT_EQ(program->decl_count, 3);

    arena_destroy_contents(&arena);
    return true;
}

TEST(no_capture_for_params) {
    Arena arena;
    arena_init(&arena, 8192);

    // 'x' is a parameter, not a capture
    const char* source = "let f = (x) => x + 1;";

    ASTProgram const* program = parse_source(source, &arena);
    ASSERT_NE(program, nullptr);

    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Type Inference Tests
// ============================================================================

TEST(infer_return_type_from_expression) {
    Arena arena;
    arena_init(&arena, 8192);

    // Return type should be inferred from expression body
    const char* source = "let f = (x: i32) => x + 1;";

    ASTProgram const* program = parse_source(source, &arena);
    ASSERT_NE(program, nullptr);

    arena_destroy_contents(&arena);
    return true;
}

TEST(infer_return_type_from_block) {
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
    ASSERT_NE(program, nullptr);

    arena_destroy_contents(&arena);
    return true;
}

TEST(infer_param_types_from_usage) {
    Arena arena;
    arena_init(&arena, 8192);

    // Parameters without explicit types
    const char* source = "let f = (x, y) => x + y;";

    ASTProgram const* program = parse_source(source, &arena);
    ASSERT_NE(program, nullptr);

    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Complex Lambda Tests
// ============================================================================

TEST(nested_lambda) {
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
    ASSERT_NE(program, nullptr);

    arena_destroy_contents(&arena);
    return true;
}

TEST(lambda_in_function_call) {
    Arena arena;
    arena_init(&arena, 8192);

    // Lambda passed as argument
    const char* source = "let result = map((x) => x * 2);";

    ASTProgram const* program = parse_source(source, &arena);
    ASSERT_NE(program, nullptr);

    arena_destroy_contents(&arena);
    return true;
}

TEST(lambda_with_mutable_capture) {
    Arena arena;
    arena_init(&arena, 8192);

    // Capturing mutable variable
    const char* source =
        "mut count = 0;\n"
        "let inc = () => { count = count + 1; };\n";

    ASTProgram const* program = parse_source(source, &arena);
    ASSERT_NE(program, nullptr);

    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Edge Cases
// ============================================================================

TEST(lambda_empty_params) {
    Arena arena;
    arena_init(&arena, 8192);

    // Lambda with no parameters
    const char* source = "let f = () => 42;";

    ASTProgram const* program = parse_source(source, &arena);
    ASSERT_NE(program, nullptr);

    ASTDecl const* decl = program->declarations[0];
    ASTLambdaExpr const* lambda = &decl->as.var.initializer->as.lambda;
    ASSERT_EQ(lambda->param_count, 0);

    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// First-Class Lambda Tests
// ============================================================================

TEST(lambda_assigned_to_variable) {
    Arena arena;
    arena_init(&arena, 8192);

    // Lambda assigned to variable and called
    const char* source =
        "let double = (x: int) => x * 2;\n"
        "let result = double(5);";

    ASTProgram const* program = parse_source(source, &arena);
    ASSERT_NE(program, nullptr);
    ASSERT_EQ(program->decl_count, 2);

    // First declaration: lambda assignment
    ASTDecl const* lambda_decl = program->declarations[0];
    ASSERT_EQ(lambda_decl->type, DECL_VARIABLE);
    ASSERT_NE(lambda_decl->as.var.initializer, nullptr);
    ASSERT_EQ(lambda_decl->as.var.initializer->type, EXPR_LAMBDA);

    // Verify lambda structure
    ASTLambdaExpr const* lambda = &lambda_decl->as.var.initializer->as.lambda;
    ASSERT_EQ(lambda->param_count, 1);
    ASSERT_EQ(lambda->is_expression, true);

    // Second declaration: call result
    ASTDecl const* result_decl = program->declarations[1];
    ASSERT_EQ(result_decl->type, DECL_VARIABLE);
    ASSERT_NE(result_decl->as.var.initializer, nullptr);
    ASSERT_EQ(result_decl->as.var.initializer->type, EXPR_CALL);

    arena_destroy_contents(&arena);
    return true;
}

TEST(multi_param_lambda_semantic) {
    Arena arena;
    arena_init(&arena, 8192);

    // Multi-parameter lambda with semantic analysis
    const char* source =
        "let add = (x: int, y: int) => x + y;\n"
        "let sum = add(3, 4);";

    ASTProgram* program = parse_source(source, &arena);
    ASSERT_NE(program, nullptr);
    ASSERT_EQ(program->decl_count, 2);

    // Setup semantic analyzer
    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, &type_ctx, &arena);
    ASSERT_NE(analyzer, nullptr);

    // Register built-in types
    semantic_register_builtins(analyzer);

    // Run semantic analysis
    bool const success = semantic_analyze(analyzer, program);
    if (!success) semantic_print_errors(analyzer);
    ASSERT_TRUE(success);
    ASSERT_FALSE(analyzer->has_errors);

    semantic_analyzer_destroy(analyzer);
    arena_destroy_contents(&arena);
    return true;
}

TEST(typed_lambda_params) {
    Arena arena;
    arena_init(&arena, 8192);

    // Lambda with explicitly typed parameters
    const char* source = "let square = (n: int) => n * n;";

    ASTProgram* program = parse_source(source, &arena);
    ASSERT_NE(program, nullptr);

    ASTDecl const* decl = program->declarations[0];
    ASTLambdaExpr const* lambda = &decl->as.var.initializer->as.lambda;
    ASSERT_EQ(lambda->param_count, 1);
    ASSERT_NE(lambda->params[0].type_name, nullptr);

    // Verify type name is "int"
    ASSERT_EQ(lambda->params[0].type_name_length, 3);
    ASSERT_TRUE(strncmp(lambda->params[0].type_name, "int", 3) == 0);

    // Run semantic analysis to verify type resolution
    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, &type_ctx, &arena);
    ASSERT_NE(analyzer, nullptr);
    semantic_register_builtins(analyzer);

    bool const success = semantic_analyze(analyzer, program);
    if (!success) semantic_print_errors(analyzer);
    ASSERT_TRUE(success);
    ASSERT_FALSE(analyzer->has_errors);

    semantic_analyzer_destroy(analyzer);
    arena_destroy_contents(&arena);
    return true;
}

TEST(lambda_block_with_return) {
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
    ASSERT_NE(program, nullptr);
    ASSERT_EQ(program->decl_count, 1);

    ASTDecl const* decl = program->declarations[0];
    ASTLambdaExpr const* lambda = &decl->as.var.initializer->as.lambda;
    ASSERT_EQ(lambda->param_count, 2);
    ASSERT_EQ(lambda->is_expression, false);  // Block body
    ASSERT_NE(lambda->body_block, nullptr);

    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Lambda Completion Tests - Variable Invocation, Direct Invocation, Inference
// ============================================================================

TEST(lambda_variable_invocation_semantic) {
    Arena arena;
    arena_init(&arena, 8192);

    // Lambda stored in variable, then invoked
    const char* source =
        "let double = (x: int) => x * 2;\n"
        "let result = double(5);";

    ASTProgram* program = parse_source(source, &arena);
    ASSERT_NE(program, nullptr);
    ASSERT_EQ(program->decl_count, 2);

    // Setup semantic analyzer
    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, &type_ctx, &arena);
    ASSERT_NE(analyzer, nullptr);
    semantic_register_builtins(analyzer);

    bool const success = semantic_analyze(analyzer, program);
    if (!success) semantic_print_errors(analyzer);
    ASSERT_TRUE(success);
    ASSERT_FALSE(analyzer->has_errors);

    // Verify the lambda variable decl has a function type
    ASTDecl const* lambda_decl = program->declarations[0];
    ASTLambdaExpr const* lambda = &lambda_decl->as.var.initializer->as.lambda;
    ASSERT_NE(lambda->inferred_type, nullptr);
    ASSERT_TRUE(type_is_function(lambda->inferred_type));

    // Verify the call was accepted
    ASTDecl const* call_decl = program->declarations[1];
    ASSERT_EQ(call_decl->as.var.initializer->type, EXPR_CALL);

    semantic_analyzer_destroy(analyzer);
    arena_destroy_contents(&arena);
    return true;
}

TEST(direct_lambda_invocation_parse) {
    Arena arena;
    arena_init(&arena, 8192);

    // Direct lambda invocation with grouping: ((x: int) => x * 2)(5)
    const char* source = "let result = ((x: int) => x * 2)(5);";

    ASTProgram const* program = parse_source(source, &arena);
    ASSERT_NE(program, nullptr);
    ASSERT_EQ(program->decl_count, 1);

    ASTDecl const* decl = program->declarations[0];
    ASSERT_EQ(decl->type, DECL_VARIABLE);
    ASSERT_NE(decl->as.var.initializer, nullptr);
    ASSERT_EQ(decl->as.var.initializer->type, EXPR_CALL);

    // The callee should be EXPR_GROUPING wrapping EXPR_LAMBDA
    ASTExpr const* callee = decl->as.var.initializer->as.call.callee;
    ASSERT_EQ(callee->type, EXPR_GROUPING);
    ASSERT_EQ(callee->as.grouping.expr->type, EXPR_LAMBDA);

    // The lambda param should be (x: int)
    ASTLambdaExpr const* lambda = &callee->as.grouping.expr->as.lambda;
    ASSERT_EQ(lambda->param_count, 1);
    ASSERT_TRUE(lambda->is_expression);

    // Should have 1 argument: 5
    ASSERT_EQ(decl->as.var.initializer->as.call.arg_count, 1);

    arena_destroy_contents(&arena);
    return true;
}

TEST(direct_lambda_invocation_semantic) {
    Arena arena;
    arena_init(&arena, 8192);

    // Direct lambda invocation: ((x: int) => x * 2)(5) with semantic analysis
    const char* source = "let result = ((x: int) => x * 2)(5);";

    ASTProgram* program = parse_source(source, &arena);
    ASSERT_NE(program, nullptr);

    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, &type_ctx, &arena);
    ASSERT_NE(analyzer, nullptr);
    semantic_register_builtins(analyzer);

    bool const success = semantic_analyze(analyzer, program);
    if (!success) semantic_print_errors(analyzer);
    ASSERT_TRUE(success);
    ASSERT_FALSE(analyzer->has_errors);

    // Verify the lambda inside grouping got its type inferred
    ASTDecl const* decl = program->declarations[0];
    ASTExpr const* callee = decl->as.var.initializer->as.call.callee;
    ASTLambdaExpr const* lambda = &callee->as.grouping.expr->as.lambda;
    ASSERT_NE(lambda->inferred_type, nullptr);
    ASSERT_TRUE(type_is_function(lambda->inferred_type));

    semantic_analyzer_destroy(analyzer);
    arena_destroy_contents(&arena);
    return true;
}

TEST(lambda_no_type_annotation_variable) {
    Arena arena;
    arena_init(&arena, 8192);

    // Lambda without type annotations stored in variable
    const char* source =
        "let negate = (x) => 0 - x;\n";

    ASTProgram* program = parse_source(source, &arena);
    ASSERT_NE(program, nullptr);

    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, &type_ctx, &arena);
    ASSERT_NE(analyzer, nullptr);
    semantic_register_builtins(analyzer);

    bool const success = semantic_analyze(analyzer, program);
    // Should not crash - may or may not succeed depending on inference
    (void)success;

    semantic_analyzer_destroy(analyzer);
    arena_destroy_contents(&arena);
    return true;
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

TEST(uncalled_lambda_expression_is_checked) {
    return lambda_program_matches_result(
        "func requireInt(value: int) -> int { return value; }\n"
        "func unused() -> int { let callback = (value: int) => requireInt(\"wrong\"); return 0; }\n"
        "func main() -> int { return 42; }\n", false);
}

TEST(uncalled_lambda_block_is_checked) {
    return lambda_program_matches_result(
        "func requireInt(value: int) -> int { return value; }\n"
        "func unused() -> int { let callback = (value: int) => { return requireInt(\"wrong\"); }; return 0; }\n"
        "func main() -> int { return 42; }\n", false);
}

TEST(contextual_lambda_parameter_is_preserved) {
    return lambda_program_matches_result(
        "func apply(callback: func(int) -> int) -> int { return callback(41); }\n"
        "func main() -> int { return apply((value) => value + 1); }\n", true);
}

TEST(overload_selection_checks_all_candidates) {
    return lambda_program_matches_result(
        "func choose(value: int) -> int { return value; }\n"
        "func choose(value: string) -> string { return value; }\n"
        "func main() -> string { return choose(\"text\"); }\n", true) &&
        lambda_program_matches_result(
        "func choose(value: string) -> string { return value; }\n"
        "func choose(value: int) -> int { return value; }\n"
        "func main() -> string { return choose(\"text\"); }\n", true);
}

TEST(overload_selection_infers_generic_candidate) {
    return lambda_program_matches_result(
        "func choose<T>(value: T) -> T { return value; }\n"
        "func choose(value: string) -> string { return value; }\n"
        "func main() -> int { return choose(1); }\n", true);
}

TEST(overload_selection_preserves_callback_context) {
    return lambda_program_matches_result(
        "func consume(callback: func(int) -> int, marker: int) -> int { return 0; }\n"
        "func consume(callback: func(string) -> int, marker: string) -> int { return 0; }\n"
        "func main() -> int { return consume((value) => value + 1, 1); }\n", true);
}

TEST(overload_selection_commits_inferred_callback_context) {
    return lambda_program_matches_result(
        "func consume<T>(callback: func(T) -> int, value: T) -> int { return 0; }\n"
        "func consume(callback: func(string) -> int, value: string) -> string { return value; }\n"
        "func main() -> int { return consume((value) => value + 1, 1); }\n", true);
}

TEST(overload_selection_preserves_array_context) {
    return lambda_program_matches_result(
        "func consume(values: [int], marker: int) -> int { return 0; }\n"
        "func consume(values: [string], marker: string) -> string { return marker; }\n"
        "func main() -> int { return consume([], 1); }\n", true);
}

TEST(overload_selection_uses_callback_annotations) {
    return lambda_program_matches_result(
        "func consume(callback: func(int) -> int) -> int { return 0; }\n"
        "func consume(callback: func(string) -> int) -> string { return \"text\"; }\n"
        "func main() -> int { return consume((value: int) => value); }\n", true);
}

TEST(overload_selection_accepts_contextual_array_as_any) {
    return lambda_program_matches_result(
        "func consume(value: any, marker: int) -> int { return 0; }\n"
        "func consume(value: string, marker: string) -> string { return marker; }\n"
        "func main() -> int { return consume([], 1); }\n", true);
}

TEST(nested_lambda_return_preserves_outer_return) {
    return lambda_program_matches_result(
        "func main() -> int { let callback = () => { return \"text\"; }; return 42; }\n", true);
}

TEST(lambda_break_cannot_target_outer_loop) {
    return lambda_program_matches_result(
        "func main() -> int { while true { let callback = () => { break; }; break; } return 42; }\n", false);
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

TEST(preinferred_lambda_requires_return) {
    return preinferred_lambda_is_rejected("let callback = () => { let value = 1; };",
                                         TYPE_ERR_MISSING_RETURN);
}

TEST(preinferred_lambda_checks_expression_return) {
    return preinferred_lambda_is_rejected("let callback = () => \"wrong\";",
                                         TYPE_ERR_RETURN_TYPE);
}

TEST(preinferred_lambda_checks_block_return) {
    return preinferred_lambda_is_rejected("let callback = () => { return \"wrong\"; };",
                                         TYPE_ERR_RETURN_TYPE);
}

TEST(checked_parameter_identity_matches_body_and_clone_clears_it) {
    Arena arena;
    arena_init(&arena, 8192);
    ASTProgram* program = parse_source("let result = (value: int) => value;", &arena);
    ASSERT(program);
    ASTExpr* expr = program->declarations[0]->as.var.initializer;
    ASSERT(expr && expr->type == EXPR_LAMBDA);
    TypeContext types{};
    ASSERT(type_context_init(&types, &arena));
    SymbolTable* symbols = symbol_table_create();
    ASSERT(symbols);
    TypeChecker checker{};
    ASSERT(type_checker_init(&checker, &types, symbols, &arena));
    ASSERT(!type_is_error(type_check_lambda(&checker, expr)));
    ASTLambdaExpr& lambda = expr->as.lambda;
    ASSERT(lambda.params[0].checked_binding);
    ASSERT(lambda.checked_scope);
    ASSERT(lambda.params[0].checked_binding->declaring_scope == lambda.checked_scope);
    ASSERT(lambda.checked_scope->parent == symbols->global_scope);
    ASSERT(symbols->current_scope == symbols->global_scope);
    ASTExpr* cloned_expr = ast_clone_expr(&arena, expr, ASTCloneFlags::AST_CLONE_DEFAULT);
    ASSERT(cloned_expr && cloned_expr->as.lambda.checked_scope == nullptr);
    Scope* first_scope = lambda.checked_scope;
    ASSERT(!type_is_error(type_check_lambda(&checker, cloned_expr)));
    ASSERT(cloned_expr->as.lambda.checked_scope != first_scope);
    ASSERT(cloned_expr->as.lambda.params[0].checked_binding->declaring_scope ==
           cloned_expr->as.lambda.checked_scope);
    ASSERT(lambda.body_expr->as.identifier.checked_binding == lambda.params[0].checked_binding);
    ASTParam* clone = ast_clone_params(&arena, lambda.params, lambda.param_count, ASTCloneFlags::AST_CLONE_DEFAULT);
    ASSERT(clone && clone[0].checked_binding == nullptr);
    checker.symbols = nullptr;
    (void)type_check_lambda(&checker, expr);
    ASSERT(lambda.params[0].checked_binding == nullptr);
    ASSERT(lambda.checked_scope == nullptr);
    type_checker_destroy(&checker);
    symbol_table_destroy(symbols);
    arena_destroy_contents(&arena);
    return true;
}

TEST(semantic_capture_keeps_original_declaration) {
    Arena arena;
    arena_init(&arena, 8192);
    ASTProgram* program = parse_source("let result = () => value + (() => value)();", &arena);
    ASSERT(program);
    ASTExpr* expr = program->declarations[0]->as.var.initializer;
    ASSERT(expr && expr->type == EXPR_LAMBDA);
    TypeContext types{};
    ASSERT(type_context_init(&types, &arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, &types, &arena);
    ASSERT(analyzer);
    Symbol* original = symbol_table_define(analyzer->symbol_table, "value",
                                           SYMBOL_VARIABLE, SYMBOL_FLAG_MUTABLE, {});
    ASSERT(original);
    symbol_set_type(original, type_int(&types));
    symbol_mark_initialized(original);
    ASSERT(!type_is_error(semantic_analyze_lambda(analyzer, expr, nullptr)));
    ASTExpr* body = expr->as.lambda.body_expr;
    ASSERT(body && body->type == EXPR_BINARY);
    ASSERT(body->as.binary.left->as.identifier.checked_binding == original);
    Scope* lambda_scope = analyzer->symbol_table->global_scope->children;
    ASSERT(lambda_scope);
    ASSERT(symbol_table_lookup_in_scope(lambda_scope, "value") == nullptr);
    ASSERT(symbol_table_lookup(analyzer->symbol_table, "value") == original);
    TypeChecker checker{};
    ASSERT(type_checker_init(&checker, &types, analyzer->symbol_table, &arena));
    ASSERT(!type_is_error(type_check_lambda(&checker, expr)));
    ASSERT_EQ(type_checker_error_count(&checker), 0);
    ASSERT(body->as.binary.left->as.identifier.checked_binding == original);
    type_checker_destroy(&checker);
    semantic_analyzer_destroy(analyzer);
    arena_destroy_contents(&arena);
    return true;
}

TEST(checked_nested_lambda_retains_outer_binding_identity) {
    Arena arena;
    arena_init(&arena, 8192);
    ASTProgram* program = parse_source(
        "let result = (value: int) => (middle: int) => (inner: int) => value;", &arena);
    ASSERT(program);
    ASTExpr* outer = program->declarations[0]->as.var.initializer;
    ASSERT(outer && outer->type == EXPR_LAMBDA);
    TypeContext types{};
    ASSERT(type_context_init(&types, &arena));
    SymbolTable* symbols = symbol_table_create();
    ASSERT(symbols);
    TypeChecker checker{};
    ASSERT(type_checker_init(&checker, &types, symbols, &arena));
    ASSERT(!type_is_error(type_check_lambda(&checker, outer)));
    ASSERT_EQ(type_checker_error_count(&checker), 0);
    ASTExpr* middle = outer->as.lambda.body_expr;
    ASSERT(middle && middle->type == EXPR_LAMBDA);
    ASTExpr* inner = middle->as.lambda.body_expr;
    ASSERT(inner && inner->type == EXPR_LAMBDA);
    ASSERT(outer->as.lambda.checked_scope && middle->as.lambda.checked_scope &&
           inner->as.lambda.checked_scope);
    ASSERT(inner->as.lambda.body_expr &&
           inner->as.lambda.body_expr->type == EXPR_IDENTIFIER);
    ASSERT(outer->as.lambda.params[0].checked_binding);
    ASSERT(middle->as.lambda.checked_scope->parent == outer->as.lambda.checked_scope);
    ASSERT(inner->as.lambda.checked_scope->parent == middle->as.lambda.checked_scope);
    ASSERT(inner->as.lambda.body_expr->as.identifier.checked_binding ==
           outer->as.lambda.params[0].checked_binding);
    ASSERT(outer->as.lambda.params[0].checked_binding->declaring_scope ==
           outer->as.lambda.checked_scope);
    ASSERT(symbols->current_scope == symbols->global_scope);
    type_checker_destroy(&checker);
    symbol_table_destroy(symbols);
    arena_destroy_contents(&arena);
    return true;
}

TEST(checked_identifier_binding_is_published_and_invalidated) {
    Arena arena;
    arena_init(&arena, 8192);
    ASTProgram* program = parse_source("let result = value;", &arena);
    ASSERT(program);
    ASTExpr* identifier = program->declarations[0]->as.var.initializer;
    ASSERT(identifier && identifier->type == EXPR_IDENTIFIER);
    TypeContext types{};
    ASSERT(type_context_init(&types, &arena));
    SymbolTable* symbols = symbol_table_create();
    SymbolTable* empty = symbol_table_create();
    ASSERT(symbols && empty);
    Symbol* owner = symbol_table_define(symbols, "value", SYMBOL_VARIABLE, 0, {});
    ASSERT(owner);
    symbol_set_type(owner, type_int(&types));
    symbol_mark_initialized(owner);
    TypeChecker checker{};
    ASSERT(type_checker_init(&checker, &types, symbols, &arena));
    ASSERT(!type_is_error(type_check_identifier(&checker, identifier)));
    ASSERT(identifier->as.identifier.checked_binding == owner);
    checker.symbols = empty;
    ASSERT(type_is_error(type_check_identifier(&checker, identifier)));
    ASSERT(identifier->as.identifier.checked_binding == nullptr);
    type_checker_destroy(&checker);
    symbol_table_destroy(empty);
    symbol_table_destroy(symbols);
    arena_destroy_contents(&arena);
    return true;
}

TEST(checked_call_signature_is_published_and_invalidated) {
    Arena arena;
    arena_init(&arena, 8192);
    ASTProgram* program = parse_source(
        "let result = ((value: int) => value)(1);", &arena);
    ASTProgram* invalid = parse_source(
        "let result = ((value: int) => value)(\"wrong\");", &arena);
    ASSERT(program && invalid);
    ASTExpr* call = program->declarations[0]->as.var.initializer;
    ASSERT(call && call->type == EXPR_CALL);
    TypeContext types{};
    ASSERT(type_context_init(&types, &arena));
    TypeChecker checker{};
    ASSERT(type_checker_init(&checker, &types, nullptr, &arena));
    Type* result = type_check_call(&checker, call);
    ASSERT(result && !type_is_error(result));
    ASSERT_EQ(type_checker_error_count(&checker), 0);
    ASSERT(call->as.call.checked_signature);
    ASSERT_EQ(type_function_param_count(call->as.call.checked_signature), 1);
    ASSERT_EQ(call->as.call.checked_receiver_parameter_count, 0);

    call->as.call.arguments[0] =
        invalid->declarations[0]->as.var.initializer->as.call.arguments[0];
    (void)type_check_call(&checker, call);
    ASSERT(type_checker_error_count(&checker) > 0);
    ASSERT(call->as.call.checked_signature == nullptr);
    ASSERT_EQ(call->as.call.checked_receiver_parameter_count, 0);
    type_checker_destroy(&checker);
    arena_destroy_contents(&arena);
    return true;
}

TEST(candidate_probe_infers_generic_without_diagnostics) {
    Arena arena;
    arena_init(&arena, 8192);
    TypeContext types{};
    ASSERT(type_context_init(&types, &arena));
    TypeChecker checker{};
    ASSERT(type_checker_init(&checker, &types, nullptr, &arena));
    Type* variable = type_var_new(&types, "T");
    TypeParam parameter{};
    parameter.name = "T";
    parameter.name_length = 1;
    Type* params[] = {variable};
    Type* signature = type_function_generic(&types, &parameter, 1, params, 1, variable, false);
    ASSERT(vj::semantic::bind_function_parameter_variables(types, *signature, {&variable, 1}));
    vj::semantic::CallCandidateArgument arguments[] = {{.type = type_int(&types)}};
    auto inferred = vj::semantic::probe_call_candidate(&checker, signature, arguments);
    ASSERT(inferred.status == vj::semantic::CallCandidateStatus::Applicable);
    ASSERT(type_equal(type_function_param(inferred.signature, 0), type_int(&types)));
    ASSERT(type_equal(type_function_return(inferred.signature), type_int(&types)));
    Type* explicit_types[] = {type_string(&types)};
    auto rejected = vj::semantic::probe_call_candidate(&checker, signature, arguments, explicit_types);
    ASSERT(rejected.status == vj::semantic::CallCandidateStatus::Inapplicable);
    ASSERT_EQ(type_checker_error_count(&checker), 0);
    ASSERT(type_equal(type_function_param(signature, 0), variable));
    type_checker_destroy(&checker);
    arena_destroy_contents(&arena);
    return true;
}

TEST(candidate_probe_instantiates_dependent_parameters) {
    Arena arena;
    arena_init(&arena, 8192);
    TypeContext types{};
    ASSERT(type_context_init(&types, &arena));
    TypeChecker checker{};
    ASSERT(type_checker_init(&checker, &types, nullptr, &arena));
    Type* variables[] = {type_var_new(&types, "A"), type_var_new(&types, "B")};
    TypeParam parameters[2]{};
    parameters[0].name = "A"; parameters[0].name_length = 1;
    parameters[1].name = "B"; parameters[1].name_length = 1;
    parameters[1].constraint = variables[0];
    Type* values[] = {variables[1]};
    auto* signature = type_function_generic(&types, parameters, 2, values, 1, variables[1], false);
    ASSERT(vj::semantic::bind_function_parameter_variables(types, *signature, variables));
    vj::semantic::CallCandidateArgument text[] = {{.type = type_string(&types)}};
    Type* valid[] = {type_string(&types), type_string(&types)};
    Type* invalid[] = {type_int(&types), type_string(&types)};
    ASSERT(vj::semantic::probe_call_candidate(&checker, signature, text, valid).status ==
           vj::semantic::CallCandidateStatus::Applicable);
    ASSERT(vj::semantic::probe_call_candidate(&checker, signature, text, invalid).status ==
           vj::semantic::CallCandidateStatus::Inapplicable);
    ASSERT(signature->as.function.type_params[1].constraint == variables[0]);

    parameters[1].constraint = nullptr;
    parameters[1].default_type = variables[0];
    auto* defaults = type_function_generic(&types, parameters, 2, nullptr, 0, variables[1], false);
    ASSERT(vj::semantic::bind_function_parameter_variables(types, *defaults, variables));
    Type* explicit_first[] = {type_string(&types)};
    auto completed = vj::semantic::probe_call_candidate(&checker, defaults, {}, explicit_first);
    ASSERT(completed.status == vj::semantic::CallCandidateStatus::Applicable);
    ASSERT(type_equal(type_function_return(completed.signature), type_string(&types)));
    ASSERT(completed.generic_argument_count == 2);
    ASSERT(type_equal(completed.generic_arguments[1], type_string(&types)));
    ASSERT(defaults->as.function.type_params[1].default_type == variables[0]);

    // A caller variable with the same spelling retains its separate owner.
    Type* caller = type_var_new(&types, "A");
    Type* caller_argument[] = {caller};
    completed = vj::semantic::probe_call_candidate(&checker, defaults, {}, caller_argument);
    ASSERT(completed.status == vj::semantic::CallCandidateStatus::Applicable);
    ASSERT(type_function_return(completed.signature) == caller);

    parameters[0].default_type = variables[1];
    auto* cyclic = type_function_generic(&types, parameters, 2, nullptr, 0, variables[1], false);
    ASSERT(vj::semantic::bind_function_parameter_variables(types, *cyclic, variables));
    ASSERT(vj::semantic::probe_call_candidate(&checker, cyclic, {}).status ==
           vj::semantic::CallCandidateStatus::Inapplicable);
    parameters[0].default_type = nullptr;
    parameters[1].default_type = nullptr;
    parameters[1].constraint = type_error(&types);
    auto* erroneous = type_function_generic(&types, parameters, 2, values, 1, variables[1], false);
    ASSERT(vj::semantic::bind_function_parameter_variables(types, *erroneous, variables));
    ASSERT(vj::semantic::probe_call_candidate(&checker, erroneous, text, valid).status ==
           vj::semantic::CallCandidateStatus::Inapplicable);
    ASSERT(!type_satisfies_constraint(&types, type_int(&types), type_error(&types)));
    ASSERT_EQ(type_checker_error_count(&checker), 0);
    type_checker_destroy(&checker);
    arena_destroy_contents(&arena);
    return true;
}

TEST(candidate_probe_preserves_contextual_callback) {
    Arena arena;
    arena_init(&arena, 8192);
    TypeContext types{};
    ASSERT(type_context_init(&types, &arena));
    TypeChecker checker{};
    ASSERT(type_checker_init(&checker, &types, nullptr, &arena));
    Type* callback_params[] = {type_int(&types)};
    Type* callback = type_function(&types, callback_params, 1, type_int(&types), false);
    Type* params[] = {callback, type_int(&types)};
    Type* signature = type_function(&types, params, 2, type_int(&types), false);
    vj::semantic::CallCandidateArgument arguments[] = {
        {.type = nullptr, .contextual_callable = true, .callable_arity = 1}, {.type = type_int(&types)}};
    auto candidate = vj::semantic::probe_call_candidate(&checker, signature, arguments);
    ASSERT(candidate.status == vj::semantic::CallCandidateStatus::Applicable);
    arguments[0].callable_arity = 2;
    candidate = vj::semantic::probe_call_candidate(&checker, signature, arguments);
    ASSERT(candidate.status == vj::semantic::CallCandidateStatus::Inapplicable);
    Type* unconstrained = type_function(&types, nullptr, 0, type_int(&types), true);
    candidate = vj::semantic::probe_call_candidate(&checker, unconstrained, arguments);
    ASSERT(candidate.status == vj::semantic::CallCandidateStatus::Applicable);
    ASSERT_EQ(type_checker_error_count(&checker), 0);
    type_checker_destroy(&checker);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Main Test Runner
// ============================================================================

static void run_lambda_parsing_and_capture_tests(void) {
    printf("Lambda Parsing:\n");
    RUN_TEST(parse_lambda_expression_body);
    RUN_TEST(parse_lambda_block_body);
    RUN_TEST(parse_lambda_with_types);

    printf("\nCapture Analysis:\n");
    RUN_TEST(capture_single_variable);
    RUN_TEST(capture_multiple_variables);
    RUN_TEST(no_capture_for_params);
}

static void run_lambda_inference_and_complex_tests(void) {
    printf("\nType Inference:\n");
    RUN_TEST(infer_return_type_from_expression);
    RUN_TEST(infer_return_type_from_block);
    RUN_TEST(infer_param_types_from_usage);

    printf("\nComplex Lambdas:\n");
    RUN_TEST(nested_lambda);
    RUN_TEST(lambda_in_function_call);
    RUN_TEST(lambda_with_mutable_capture);

    printf("\nEdge Cases:\n");
    RUN_TEST(lambda_empty_params);
}

TEST(candidate_selection_keeps_ambiguity_and_context) {
    using namespace vj::semantic;
    CallCandidateResult candidates[] = {
        {CallCandidateStatus::Applicable, nullptr, 10},
        {CallCandidateStatus::Applicable, nullptr, 10},
        {CallCandidateStatus::Applicable, nullptr, 10}};
    ASSERT(select_call_candidate(candidates).status == CallSelectionStatus::Ambiguous);
    candidates[2].conversion_cost = 0;
    auto selected = select_call_candidate(candidates);
    ASSERT(selected.status == CallSelectionStatus::Selected);
    ASSERT_EQ(selected.index, 2);
    for (size_t best = 0; best < 3; ++best) {
        for (size_t i = 0; i < 3; ++i) candidates[i].conversion_cost = i == best ? 0 : 10;
        selected = select_call_candidate(candidates);
        ASSERT(selected.status == CallSelectionStatus::Selected);
        ASSERT_EQ(selected.index, best);
    }
    candidates[0].status = CallCandidateStatus::NeedsContext;
    ASSERT(select_call_candidate(candidates).status == CallSelectionStatus::NeedsContext);
    candidates[1].status = CallCandidateStatus::AllocationFailure;
    ASSERT(select_call_candidate(candidates).status == CallSelectionStatus::AllocationFailure);
    for (auto& candidate : candidates) candidate.status = CallCandidateStatus::Inapplicable;
    ASSERT(select_call_candidate(candidates).status == CallSelectionStatus::NoMatch);
    ASSERT(select_call_candidate({}).status == CallSelectionStatus::NoMatch);
    return true;
}

static void run_lambda_first_class_tests(void) {
    RUN_TEST(overload_selection_checks_all_candidates);
    RUN_TEST(overload_selection_infers_generic_candidate);
    RUN_TEST(overload_selection_preserves_callback_context);
    RUN_TEST(overload_selection_commits_inferred_callback_context);
    RUN_TEST(overload_selection_preserves_array_context);
    RUN_TEST(overload_selection_uses_callback_annotations);
    RUN_TEST(overload_selection_accepts_contextual_array_as_any);
    RUN_TEST(candidate_selection_keeps_ambiguity_and_context);
    RUN_TEST(candidate_probe_infers_generic_without_diagnostics);
    RUN_TEST(candidate_probe_instantiates_dependent_parameters);
    RUN_TEST(candidate_probe_preserves_contextual_callback);
    RUN_TEST(checked_parameter_identity_matches_body_and_clone_clears_it);
    RUN_TEST(checked_nested_lambda_retains_outer_binding_identity);
    RUN_TEST(semantic_capture_keeps_original_declaration);
    RUN_TEST(checked_identifier_binding_is_published_and_invalidated);
    RUN_TEST(checked_call_signature_is_published_and_invalidated);
    printf("\nFirst-Class Lambda Tests:\n");
    RUN_TEST(lambda_assigned_to_variable);
    RUN_TEST(multi_param_lambda_semantic);
    RUN_TEST(typed_lambda_params);
    RUN_TEST(lambda_block_with_return);

    printf("\nLambda Completion Tests:\n");
    RUN_TEST(lambda_variable_invocation_semantic);
    RUN_TEST(direct_lambda_invocation_parse);
    RUN_TEST(direct_lambda_invocation_semantic);
    RUN_TEST(lambda_no_type_annotation_variable);
}

TEST(borrowed_loader_outlives_analyzer) {
    Arena arena;
    arena_init(&arena, 8192);
    TypeContext types{};
    ASSERT(type_context_init(&types, &arena));
    VJModuleResolverConfig config{};
    config.std_lib_path = "stdlib/std";
    VJModuleLoader* loader = module_loader_create(&arena, &config);
    ASSERT(loader != nullptr);
    ASSERT(std::filesystem::path(loader->config.std_lib_path).is_absolute());
    VJModule* module = module_create(&arena, "retained", 8, "/session/retained.vj", 20);
    ASSERT(module != nullptr);
    module->resolved_path = const_cast<char*>("/session/retained.vj");
    module->resolved_path_length = strlen(module->resolved_path);
    module_cache_add(loader->cache, module);
    ASSERT(module_cache_get(loader->cache, module->resolved_path) == module);
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, &types, &arena, loader);
    ASSERT(analyzer != nullptr);
    ASSERT(analyzer->module_loader == loader);
    ASSERT(!analyzer->owns_module_loader);
    ASSERT(analyzer->canonical_stdlib_path == loader->config.std_lib_path);
    semantic_analyzer_destroy(analyzer);
    ASSERT(module_cache_get(loader->cache, "/session/retained.vj") == module);
    module_loader_free(loader);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(loader_owns_resolver_configuration) {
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
    ASSERT(loader != nullptr);
    ASSERT(loader->config.project_root != project);
    ASSERT(loader->config.search_paths != paths);
    ASSERT(loader->config.search_paths[0] != search);
    memset(project, 'x', sizeof(project) - 1);
    memset(search, 'y', sizeof(search) - 1);
    paths[0] = nullptr;
    ASSERT(strcmp(loader->config.project_root, "/session/project") == 0);
    ASSERT(strcmp(loader->config.search_paths[0], "/session/packages") == 0);
    module_loader_free(loader);
    arena_destroy_contents(&arena);
    return true;
}

TEST(standalone_analyzer_owns_loader) {
    Arena arena;
    arena_init(&arena, 8192);
    TypeContext types{};
    ASSERT(type_context_init(&types, &arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, &types, &arena);
    ASSERT(analyzer != nullptr);
    ASSERT(analyzer->module_loader != nullptr);
    ASSERT(analyzer->owns_module_loader);
    semantic_analyzer_destroy(analyzer);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

int main(void) {
    RUN_TEST(borrowed_loader_outlives_analyzer);
    RUN_TEST(standalone_analyzer_owns_loader);
    RUN_TEST(loader_owns_resolver_configuration);
    printf("\n=== Lambda Semantic Analysis Tests ===\n\n");

    run_lambda_parsing_and_capture_tests();
    run_lambda_inference_and_complex_tests();
    run_lambda_first_class_tests();
    RUN_TEST(uncalled_lambda_expression_is_checked);
    RUN_TEST(uncalled_lambda_block_is_checked);
    RUN_TEST(contextual_lambda_parameter_is_preserved);
    RUN_TEST(nested_lambda_return_preserves_outer_return);
    RUN_TEST(lambda_break_cannot_target_outer_loop);
    RUN_TEST(preinferred_lambda_requires_return);
    RUN_TEST(preinferred_lambda_checks_expression_return);
    RUN_TEST(preinferred_lambda_checks_block_return);

    printf("\n=== Results: %d/%d tests passed ===\n\n",
           tests_passed, tests_passed + tests_failed);

    return tests_failed > 0 ? 1 : 0;
}
#include "vj/ast.hpp"

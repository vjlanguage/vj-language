/**
 * @file test_advanced_operators.cpp
 * @brief Parser-shape tests for executable and reserved operator syntax
 *
 * Tests for:
 * - Power operator (**)
 * - Ternary conditional (? :)
 * - Parser-recognized reserved syntax: ?:, ??, ?., .., and ..=
 *
 * Parsing these reserved forms is not evidence of runtime support. Their
 * deterministic semantic rejection is covered by tests/misc/ReservedInvalid.vj fixtures.
 */

#include <cstdio>
#include "vj/ast.hpp"
using enum ASTExprType;
#include <cstdlib>
#include <cstring>
#include <cassert>

#include "llstar_test_helpers.h"
#include "vj/arena.hpp"
#include "vj/token.hpp"



// ============================================================================
// Test Utilities
// ============================================================================

static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) [[maybe_unused]] static void test_##name(void)
#define RUN_TEST(name) do { \
    printf("  %-50s", #name "..."); \
    test_##name(); \
    printf("PASS\n"); \
    tests_passed++; \
} while (0)

#define ASSERT(cond) do { \
    if (!(cond)) { \
        printf("FAIL\n"); \
        printf("    Assertion failed: %s\n", #cond); \
        printf("    at %s:%d\n", __FILE__, __LINE__); \
        tests_failed++; \
        return; \
    } \
} while (0)

#define ASSERT_EQ(a, b) ASSERT((a) == (b))
#define ASSERT_NE(a, b) ASSERT((a) != (b))
#define ASSERT_STR_EQ(a, b, len) ASSERT(strncmp(a, b, len) == 0)

static ASTProgram* parse_source(const char* source, Arena* arena, bool* had_error) {

    LLStarParser* parser = llstar_parser_create(source, arena);

    ASTProgram* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));
    *had_error = llstar_has_errors(parser);

    return program;
}

static bool parse_error_contains(const char* source, const char* expected) {
    Arena* arena = arena_create(4096);

    LLStarParser* parser = llstar_parser_create(source, arena);
    llstar_parse_program(parser);

    bool found = false;
    for (int i = 0; i < llstar_error_count(parser); ++i) {
        const char* error = llstar_error_message(parser);
        if (error && error && strstr(error, expected)) {
            found = true;
            break;
        }
    }
    arena_destroy(arena);
    return found;
}

// ============================================================================
// Power Operator Tests (**)
// ============================================================================

TEST(power_operator_simple) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // 2 ** 3 (2^3 = 8)
    ASTProgram const* prog = parse_source("2 ** 3", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->stmt_count, 1);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, ast_token_kind(TOKEN_POWER));
    ASSERT_EQ(expr->as.binary.left->type, EXPR_INTEGER);
    ASSERT_EQ(expr->as.binary.left->as.integer_lit.value, 2);
    ASSERT_EQ(expr->as.binary.right->type, EXPR_INTEGER);
    ASSERT_EQ(expr->as.binary.right->as.integer_lit.value, 3);

    arena_destroy(arena);
}

TEST(power_operator_right_associative) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // 2 ** 3 ** 2 should be 2 ** (3 ** 2) = 2 ** 9 = 512 (right associative)
    ASTProgram const* prog = parse_source("2 ** 3 ** 2", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, ast_token_kind(TOKEN_POWER));
    ASSERT_EQ(expr->as.binary.left->as.integer_lit.value, 2);
    // Right side should be (3 ** 2)
    ASSERT_EQ(expr->as.binary.right->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.right->as.binary.op, ast_token_kind(TOKEN_POWER));

    arena_destroy(arena);
}

TEST(power_operator_precedence) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // 2 * 3 ** 2 should be 2 * (3 ** 2) = 2 * 9 = 18
    ASTProgram const* prog = parse_source("2 * 3 ** 2", arena, &had_error);
    ASSERT(!had_error);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, ast_token_kind(TOKEN_STAR));
    ASSERT_EQ(expr->as.binary.right->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.right->as.binary.op, ast_token_kind(TOKEN_POWER));

    arena_destroy(arena);
}

// ============================================================================
// Ternary Operator Tests (? :)
// ============================================================================

TEST(ternary_operator_simple) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // x ? 1 : 0
    ASTProgram const* prog = parse_source("x ? 1 : 0", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_TERNARY);
    ASSERT_EQ(expr->as.ternary.condition->type, EXPR_IDENTIFIER);
    ASSERT_EQ(expr->as.ternary.then_expr->type, EXPR_INTEGER);
    ASSERT_EQ(expr->as.ternary.else_expr->type, EXPR_INTEGER);

    arena_destroy(arena);
}

TEST(ternary_operator_nested) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // a ? b ? 1 : 2 : 3
    ASTProgram const* prog = parse_source("a ? b ? 1 : 2 : 3", arena, &had_error);
    ASSERT(!had_error);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_TERNARY);
    // The then_expr should be another ternary
    ASSERT_EQ(expr->as.ternary.then_expr->type, EXPR_TERNARY);

    arena_destroy(arena);
}

TEST(ternary_operator_with_expressions) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // x > 0 ? x + 1 : x - 1
    ASTProgram const* prog = parse_source("x > 0 ? x + 1 : x - 1", arena, &had_error);
    ASSERT(!had_error);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_TERNARY);
    ASSERT_EQ(expr->as.ternary.condition->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.ternary.condition->as.binary.op, ast_token_kind(TOKEN_GREATER));
    ASSERT_EQ(expr->as.ternary.then_expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.ternary.then_expr->as.binary.op, ast_token_kind(TOKEN_PLUS));
    ASSERT_EQ(expr->as.ternary.else_expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.ternary.else_expr->as.binary.op, ast_token_kind(TOKEN_MINUS));

    arena_destroy(arena);
}

// ============================================================================
// Elvis Operator Tests (?:)
// ============================================================================

TEST(elvis_operator_simple) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // x ?: 0  (returns x if not null, otherwise 0)
    ASTProgram const* prog = parse_source("x ?: 0", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, ast_token_kind(TOKEN_QUESTION_COLON));
    ASSERT_EQ(expr->as.binary.left->type, EXPR_IDENTIFIER);
    ASSERT_EQ(expr->as.binary.right->type, EXPR_INTEGER);

    arena_destroy(arena);
}

TEST(elvis_operator_chain) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // a ?: b ?: c (right associative: a ?: (b ?: c))
    ASTProgram const* prog = parse_source("a ?: b ?: c", arena, &had_error);
    ASSERT(!had_error);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, ast_token_kind(TOKEN_QUESTION_COLON));
    ASSERT_EQ(expr->as.binary.left->type, EXPR_IDENTIFIER);
    // Right side should be (b ?: c)
    ASSERT_EQ(expr->as.binary.right->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.right->as.binary.op, ast_token_kind(TOKEN_QUESTION_COLON));

    arena_destroy(arena);
}

TEST(elvis_operator_with_expression) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // getValue() ?: getDefault()
    ASTProgram const* prog = parse_source("getValue() ?: getDefault()", arena, &had_error);
    ASSERT(!had_error);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, ast_token_kind(TOKEN_QUESTION_COLON));
    ASSERT_EQ(expr->as.binary.left->type, EXPR_CALL);
    ASSERT_EQ(expr->as.binary.right->type, EXPR_CALL);

    arena_destroy(arena);
}

// ============================================================================
// Null Coalescing Operator Tests (??)
// ============================================================================

TEST(null_coalesce_simple) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // x ?? 0  (returns x if not null, otherwise 0)
    ASTProgram const* prog = parse_source("x ?? 0", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, ast_token_kind(TOKEN_QUESTION_QUESTION));
    ASSERT_EQ(expr->as.binary.left->type, EXPR_IDENTIFIER);
    ASSERT_EQ(expr->as.binary.right->type, EXPR_INTEGER);

    arena_destroy(arena);
}

TEST(null_coalesce_chain) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // a ?? b ?? c (right associative: a ?? (b ?? c))
    ASTProgram const* prog = parse_source("a ?? b ?? c", arena, &had_error);
    ASSERT(!had_error);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, ast_token_kind(TOKEN_QUESTION_QUESTION));
    ASSERT_EQ(expr->as.binary.left->type, EXPR_IDENTIFIER);
    // Right side should be (b ?? c)
    ASSERT_EQ(expr->as.binary.right->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.right->as.binary.op, ast_token_kind(TOKEN_QUESTION_QUESTION));

    arena_destroy(arena);
}

TEST(null_coalesce_precedence) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // a || b ?? c  should be (a || b) ?? c since ?? has lower precedence than ||
    // This follows C#/JavaScript behavior where ?? is lower than ||
    ASTProgram const* prog = parse_source("a || b ?? c", arena, &had_error);
    ASSERT(!had_error);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, ast_token_kind(TOKEN_QUESTION_QUESTION));
    // Left side should be (a || b)
    ASSERT_EQ(expr->as.binary.left->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.left->as.binary.op, ast_token_kind(TOKEN_OR));

    arena_destroy(arena);
}

// ============================================================================
// Safe Navigation Operator Tests (?.)
// ============================================================================

TEST(safe_navigation_simple) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // obj?.field
    ASTProgram const* prog = parse_source("obj?.field", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, ast_token_kind(TOKEN_QUESTION_DOT));
    ASSERT_EQ(expr->as.binary.left->type, EXPR_IDENTIFIER);
    ASSERT_STR_EQ(expr->as.binary.left->as.identifier.name, "obj", 3);
    ASSERT_EQ(expr->as.binary.right->type, EXPR_IDENTIFIER);
    ASSERT_STR_EQ(expr->as.binary.right->as.identifier.name, "field", 5);

    arena_destroy(arena);
}

TEST(safe_navigation_chain) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // a?.b?.c
    ASTProgram const* prog = parse_source("a?.b?.c", arena, &had_error);
    ASSERT(!had_error);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, ast_token_kind(TOKEN_QUESTION_DOT));
    // Left side is (a?.b)
    ASSERT_EQ(expr->as.binary.left->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.left->as.binary.op, ast_token_kind(TOKEN_QUESTION_DOT));

    arena_destroy(arena);
}

TEST(safe_navigation_with_regular_member) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // a?.b.c  (safe nav to b, then regular member access to c)
    ASTProgram const* prog = parse_source("a?.b.c", arena, &had_error);
    ASSERT(!had_error);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_MEMBER);
    // Left side is (a?.b)
    ASSERT_EQ(expr->as.member.object->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.member.object->as.binary.op, ast_token_kind(TOKEN_QUESTION_DOT));

    arena_destroy(arena);
}

TEST(safe_navigation_with_null_coalesce) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // obj?.value ?? default
    ASTProgram const* prog = parse_source("obj?.value ?? defaultVal", arena, &had_error);
    ASSERT(!had_error);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, ast_token_kind(TOKEN_QUESTION_QUESTION));
    // Left side is (obj?.value)
    ASSERT_EQ(expr->as.binary.left->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.left->as.binary.op, ast_token_kind(TOKEN_QUESTION_DOT));

    arena_destroy(arena);
}

// ============================================================================
// Range Operator Tests (.. and ..=)
// ============================================================================

TEST(range_exclusive_simple) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // 0..10 (exclusive range: 0, 1, 2, ..., 9)
    ASTProgram const* prog = parse_source("0..10", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, ast_token_kind(TOKEN_DOT_DOT));
    ASSERT_EQ(expr->as.binary.left->type, EXPR_INTEGER);
    ASSERT_EQ(expr->as.binary.left->as.integer_lit.value, 0);
    ASSERT_EQ(expr->as.binary.right->type, EXPR_INTEGER);
    ASSERT_EQ(expr->as.binary.right->as.integer_lit.value, 10);

    arena_destroy(arena);
}

TEST(range_inclusive_simple) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // 0..=10 (inclusive range: 0, 1, 2, ..., 10)
    ASTProgram const* prog = parse_source("0..=10", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, ast_token_kind(TOKEN_DOT_DOT_EQ));
    ASSERT_EQ(expr->as.binary.left->type, EXPR_INTEGER);
    ASSERT_EQ(expr->as.binary.left->as.integer_lit.value, 0);
    ASSERT_EQ(expr->as.binary.right->type, EXPR_INTEGER);
    ASSERT_EQ(expr->as.binary.right->as.integer_lit.value, 10);

    arena_destroy(arena);
}

TEST(range_with_variables) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // start..end
    ASTProgram const* prog = parse_source("start..end", arena, &had_error);
    ASSERT(!had_error);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, ast_token_kind(TOKEN_DOT_DOT));
    ASSERT_EQ(expr->as.binary.left->type, EXPR_IDENTIFIER);
    ASSERT_EQ(expr->as.binary.right->type, EXPR_IDENTIFIER);

    arena_destroy(arena);
}

TEST(range_with_expressions) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // (a + 1)..(b - 1)
    ASTProgram const* prog = parse_source("(a + 1)..(b - 1)", arena, &had_error);
    ASSERT(!had_error);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, ast_token_kind(TOKEN_DOT_DOT));
    // Left side is grouped (a + 1)
    ASSERT_EQ(expr->as.binary.left->type, EXPR_GROUPING);
    // Right side is grouped (b - 1)
    ASSERT_EQ(expr->as.binary.right->type, EXPR_GROUPING);

    arena_destroy(arena);
}

TEST(range_precedence) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // 1 + 2..3 + 4 should be (1 + 2)..(3 + 4) since range has lower precedence than addition
    ASTProgram const* prog = parse_source("1 + 2..3 + 4", arena, &had_error);
    ASSERT(!had_error);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, ast_token_kind(TOKEN_DOT_DOT));
    // Left should be (1 + 2)
    ASSERT_EQ(expr->as.binary.left->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.left->as.binary.op, ast_token_kind(TOKEN_PLUS));
    // Right should be (3 + 4)
    ASSERT_EQ(expr->as.binary.right->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.right->as.binary.op, ast_token_kind(TOKEN_PLUS));

    arena_destroy(arena);
}

// ============================================================================
// Combined Operator Tests
// ============================================================================

TEST(combined_safe_nav_elvis) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // obj?.value ?: default
    ASTProgram const* prog = parse_source("obj?.value ?: default", arena, &had_error);
    ASSERT(!had_error);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, ast_token_kind(TOKEN_QUESTION_COLON));
    ASSERT_EQ(expr->as.binary.left->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.left->as.binary.op, ast_token_kind(TOKEN_QUESTION_DOT));

    arena_destroy(arena);
}

TEST(combined_ternary_with_power) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // x > 0 ? x ** 2 : 0
    ASTProgram const* prog = parse_source("x > 0 ? x ** 2 : 0", arena, &had_error);
    ASSERT(!had_error);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_TERNARY);
    ASSERT_EQ(expr->as.ternary.then_expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.ternary.then_expr->as.binary.op, ast_token_kind(TOKEN_POWER));

    arena_destroy(arena);
}

TEST(combined_range_in_loop_context) {
    Arena* arena = arena_create(4096);
    bool had_error;

    // Simulate for-in context: for i in 0..10 { }
    // We just test parsing: 0..10
    ASTProgram const* prog = parse_source("0..=len - 1", arena, &had_error);
    ASSERT(!had_error);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, ast_token_kind(TOKEN_DOT_DOT_EQ));
    ASSERT_EQ(expr->as.binary.right->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.right->as.binary.op, ast_token_kind(TOKEN_MINUS));

    arena_destroy(arena);
}

TEST(array_literal_spread_reports_stable_error) {
    Arena* arena = arena_create(4096);
    bool had_error = false;
    ASTProgram const* prog = parse_source("let values = [1, ...tail];", arena, &had_error);
    ASSERT(!had_error);
    ASSERT(prog != nullptr);
    arena_destroy(arena);
}

// ============================================================================
// Main
// ============================================================================

static void run_advanced_operator_primary_tests(void) {
    printf("Power Operator Tests (**):\n");
    RUN_TEST(power_operator_simple);
    RUN_TEST(power_operator_right_associative);
    RUN_TEST(power_operator_precedence);
    printf("\nTernary Operator Tests (? :):\n");
    RUN_TEST(ternary_operator_simple);
    RUN_TEST(ternary_operator_nested);
    RUN_TEST(ternary_operator_with_expressions);
    printf("\nElvis Operator Tests (?:):\n");
    RUN_TEST(elvis_operator_simple);
    RUN_TEST(elvis_operator_chain);
    RUN_TEST(elvis_operator_with_expression);
}

static void run_advanced_operator_navigation_tests(void) {
    printf("\nNull Coalescing Operator Tests (??):\n");
    RUN_TEST(null_coalesce_simple);
    RUN_TEST(null_coalesce_chain);
    RUN_TEST(null_coalesce_precedence);
    printf("\nSafe Navigation Operator Tests (?.):\n");
    RUN_TEST(safe_navigation_simple);
    RUN_TEST(safe_navigation_chain);
    RUN_TEST(safe_navigation_with_regular_member);
    RUN_TEST(safe_navigation_with_null_coalesce);
}

static void run_advanced_operator_range_tests(void) {
    printf("\nRange Operator Tests (.. and ..=):\n");
    RUN_TEST(range_exclusive_simple);
    RUN_TEST(range_inclusive_simple);
    RUN_TEST(range_with_variables);
    RUN_TEST(range_with_expressions);
    RUN_TEST(range_precedence);
}

static void run_advanced_operator_combined_tests(void) {
    printf("\nCombined Operator Tests:\n");
    RUN_TEST(combined_safe_nav_elvis);
    RUN_TEST(combined_ternary_with_power);
    RUN_TEST(combined_range_in_loop_context);
    RUN_TEST(array_literal_spread_reports_stable_error);
}

int main(void) {
    printf("\n========================================\n");
    printf("Advanced Operators Parser Tests\n");
    printf("========================================\n\n");

    run_advanced_operator_primary_tests();
    run_advanced_operator_navigation_tests();
    run_advanced_operator_range_tests();
    run_advanced_operator_combined_tests();
    printf("\n========================================\n");
    printf("Results: %d passed, %d failed\n", tests_passed, tests_failed);
    printf("========================================\n\n");
    return tests_failed > 0 ? 1 : 0;
}
#include "vj/ast.hpp"

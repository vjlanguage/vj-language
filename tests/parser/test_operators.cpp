/**
 * @file test_operators.cpp
 * @brief Coverage tests for operator parsing: arithmetic, comparison, logical,
 *        bitwise, assignment, unary, ternary, range operators
 */

#include <cstdio>
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#include <cstdlib>
#include <cstring>

#include "vj/arena.hpp"
#include "vj/token.hpp"
extern "C" {
#include "llstar_test_helpers.h"
}


// ============================================================================
// Test Utilities
// ============================================================================

static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) [[maybe_unused]] static void test_##name(void)
#define RUN_TEST(name) do { \
    printf("  %-60s", #name "..."); \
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

template <typename Left, typename Right>
static bool test_equal(const Left& left, const Right& right) {
    return left == right;
}

static bool test_equal(ASTTokenKind left, VJTokenType right) {
    return left == ast_token_kind(right);
}

#define ASSERT_EQ(a, b) ASSERT(test_equal((a), (b)))
#define ASSERT_NE(a, b) ASSERT((a) != (b))

// Helper to parse source code
static ASTProgram* parse_source(const char* source, Arena* arena, bool* had_error) {
    return test_parse_program_llstar(source, arena, had_error);
}

// Helper: parse "let x = <expr>;" and return the init expression
static ASTExpr* parse_expr_from_var(const char* source, Arena* arena, bool* had_error) {
    ASTProgram const* prog = parse_source(source, arena, had_error);
    if (*had_error || prog == nullptr || prog->decl_count == 0) return nullptr;
    ASTDecl const* decl = prog->declarations[0];
    if (decl->type != DECL_VARIABLE) return nullptr;
    return decl->as.var.initializer;
}

// ============================================================================
// Arithmetic Operators
// ============================================================================

TEST(op_addition) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = 1 + 2;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(expr, nullptr);
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, TOKEN_PLUS);
    arena_destroy(arena);
}

TEST(op_subtraction) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = 10 - 3;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(expr, nullptr);
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, TOKEN_MINUS);
    arena_destroy(arena);
}

TEST(op_multiplication) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = 4 * 5;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(expr, nullptr);
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, TOKEN_STAR);
    arena_destroy(arena);
}

TEST(op_division) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = 10 / 3;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(expr, nullptr);
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, TOKEN_SLASH);
    arena_destroy(arena);
}

TEST(op_modulo) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = 10 % 3;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(expr, nullptr);
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, TOKEN_MODULO);
    arena_destroy(arena);
}

TEST(op_power) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = 2 ** 8;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(expr, nullptr);
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, TOKEN_POWER);
    arena_destroy(arena);
}

// ============================================================================
// Comparison Operators
// ============================================================================

TEST(op_equal) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a == b;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(expr, nullptr);
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, TOKEN_EQUAL);
    arena_destroy(arena);
}

TEST(op_not_equal) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a != b;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(expr, nullptr);
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, TOKEN_NOT_EQUAL);
    arena_destroy(arena);
}

TEST(op_less_than) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a < b;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(expr, nullptr);
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, TOKEN_LESS);
    arena_destroy(arena);
}

TEST(op_greater_than) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a > b;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(expr, nullptr);
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, TOKEN_GREATER);
    arena_destroy(arena);
}

TEST(op_less_equal) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a <= b;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(expr, nullptr);
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, TOKEN_LESS_EQUAL);
    arena_destroy(arena);
}

TEST(op_greater_equal) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a >= b;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(expr, nullptr);
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, TOKEN_GREATER_EQUAL);
    arena_destroy(arena);
}

// ============================================================================
// Logical Operators
// ============================================================================

TEST(op_logical_and) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a && b;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(expr, nullptr);
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, TOKEN_AND);
    arena_destroy(arena);
}

TEST(op_logical_or) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a || b;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(expr, nullptr);
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, TOKEN_OR);
    arena_destroy(arena);
}

TEST(op_logical_not) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = !flag;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(expr, nullptr);
    ASSERT_EQ(expr->type, EXPR_UNARY);
    ASSERT_EQ(expr->as.unary.op, TOKEN_NOT);
    ASSERT_EQ(expr->as.unary.prefix, true);
    arena_destroy(arena);
}

// ============================================================================
// Bitwise Operators
// ============================================================================

TEST(op_bitwise_and) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a & b;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(expr, nullptr);
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, TOKEN_BIT_AND);
    arena_destroy(arena);
}

TEST(op_bitwise_or) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a | b;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(expr, nullptr);
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, TOKEN_BIT_OR);
    arena_destroy(arena);
}

TEST(op_bitwise_xor) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a ^ b;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(expr, nullptr);
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, TOKEN_BIT_XOR);
    arena_destroy(arena);
}

TEST(op_bitwise_not) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = ~a;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(expr, nullptr);
    ASSERT_EQ(expr->type, EXPR_UNARY);
    ASSERT_EQ(expr->as.unary.op, TOKEN_BIT_NOT);
    arena_destroy(arena);
}

TEST(op_left_shift) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a << 2;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(expr, nullptr);
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, TOKEN_LEFT_SHIFT);
    arena_destroy(arena);
}

TEST(op_right_shift) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a >> 2;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(expr, nullptr);
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, TOKEN_RIGHT_SHIFT);
    arena_destroy(arena);
}

// ============================================================================
// Unary Operators
// ============================================================================

TEST(op_negate) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = -42;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(expr, nullptr);
    ASSERT_EQ(expr->type, EXPR_UNARY);
    ASSERT_EQ(expr->as.unary.op, TOKEN_MINUS);
    ASSERT_EQ(expr->as.unary.prefix, true);
    arena_destroy(arena);
}

TEST(op_double_negation) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = !!flag;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(expr, nullptr);
    ASSERT_EQ(expr->type, EXPR_UNARY);
    ASSERT_EQ(expr->as.unary.op, TOKEN_NOT);
    // Inner should also be unary
    ASSERT_EQ(expr->as.unary.operand->type, EXPR_UNARY);
    arena_destroy(arena);
}

// ============================================================================
// Ternary Operator
// ============================================================================

TEST(op_ternary) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a ? 1 : 2;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(expr, nullptr);
    ASSERT_EQ(expr->type, EXPR_TERNARY);
    ASSERT_NE(expr->as.ternary.condition, nullptr);
    ASSERT_NE(expr->as.ternary.then_expr, nullptr);
    ASSERT_NE(expr->as.ternary.else_expr, nullptr);
    arena_destroy(arena);
}

TEST(op_nested_ternary) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a ? b ? 1 : 2 : 3;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(expr, nullptr);
    ASSERT_EQ(expr->type, EXPR_TERNARY);
    // Then branch is another ternary
    ASSERT_EQ(expr->as.ternary.then_expr->type, EXPR_TERNARY);
    arena_destroy(arena);
}

// ============================================================================
// Assignment Operators
// ============================================================================

TEST(op_assign) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "func test() { x = 5; }";
    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTDecl const* decl = prog->declarations[0];
    ASTStmt const* body = decl->as.func.body;
    ASTStmt const* expr_stmt = body->as.block.statements[0];
    ASSERT_EQ(expr_stmt->type, STMT_EXPRESSION);
    ASTExpr const* expr = expr_stmt->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_ASSIGNMENT);
    ASSERT_EQ(expr->as.assign.op, TOKEN_ASSIGN);
    arena_destroy(arena);
}

TEST(op_plus_assign) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "func test() { x += 5; }";
    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTDecl const* decl = prog->declarations[0];
    ASTStmt const* body = decl->as.func.body;
    ASTStmt const* expr_stmt = body->as.block.statements[0];
    ASTExpr const* expr = expr_stmt->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_ASSIGNMENT);
    ASSERT_EQ(expr->as.assign.op, TOKEN_PLUS_ASSIGN);
    arena_destroy(arena);
}

TEST(op_minus_assign) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "func test() { x -= 3; }";
    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTDecl const* decl = prog->declarations[0];
    ASTStmt const* body = decl->as.func.body;
    ASTStmt const* expr_stmt = body->as.block.statements[0];
    ASTExpr const* expr = expr_stmt->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_ASSIGNMENT);
    ASSERT_EQ(expr->as.assign.op, TOKEN_MINUS_ASSIGN);
    arena_destroy(arena);
}

TEST(op_star_assign) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "func test() { x *= 2; }";
    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTDecl const* decl = prog->declarations[0];
    ASTStmt const* body = decl->as.func.body;
    ASTStmt const* expr_stmt = body->as.block.statements[0];
    ASTExpr const* expr = expr_stmt->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_ASSIGNMENT);
    ASSERT_EQ(expr->as.assign.op, TOKEN_STAR_ASSIGN);
    arena_destroy(arena);
}

TEST(op_slash_assign) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "func test() { x /= 4; }";
    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTDecl const* decl = prog->declarations[0];
    ASTStmt const* body = decl->as.func.body;
    ASTStmt const* expr_stmt = body->as.block.statements[0];
    ASTExpr const* expr = expr_stmt->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_ASSIGNMENT);
    ASSERT_EQ(expr->as.assign.op, TOKEN_SLASH_ASSIGN);
    arena_destroy(arena);
}

TEST(op_modulo_assign) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "func test() { x %= 3; }";
    ASTProgram const* prog = parse_source(source, arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(prog, nullptr);

    ASTDecl const* decl = prog->declarations[0];
    ASTStmt const* body = decl->as.func.body;
    ASTStmt const* expr_stmt = body->as.block.statements[0];
    ASTExpr const* expr = expr_stmt->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_ASSIGNMENT);
    ASSERT_EQ(expr->as.assign.op, TOKEN_MODULO_ASSIGN);
    arena_destroy(arena);
}

// ============================================================================
// Operator Precedence
// ============================================================================

TEST(op_precedence_mul_over_add) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    // 1 + 2 * 3 should parse as 1 + (2 * 3)
    ASTExpr const* expr = parse_expr_from_var("let x = 1 + 2 * 3;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(expr, nullptr);
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, TOKEN_PLUS);
    // Right side should be multiplication
    ASSERT_EQ(expr->as.binary.right->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.right->as.binary.op, TOKEN_STAR);
    arena_destroy(arena);
}

TEST(op_precedence_comparison_over_logical) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    // a < b && c > d => (a < b) && (c > d)
    ASTExpr const* expr = parse_expr_from_var("let x = a < b && c > d;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(expr, nullptr);
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, TOKEN_AND);
    ASSERT_EQ(expr->as.binary.left->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.left->as.binary.op, TOKEN_LESS);
    ASSERT_EQ(expr->as.binary.right->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.right->as.binary.op, TOKEN_GREATER);
    arena_destroy(arena);
}

TEST(op_precedence_parentheses) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    // (1 + 2) * 3 should parse as (1 + 2) * 3
    ASTExpr const* expr = parse_expr_from_var("let x = (1 + 2) * 3;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(expr, nullptr);
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, TOKEN_STAR);
    // Left side should be grouping containing addition
    arena_destroy(arena);
}

TEST(op_chained_comparison) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a == b && c != d;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(expr, nullptr);
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, TOKEN_AND);
    arena_destroy(arena);
}

// ============================================================================
// Complex Expressions
// ============================================================================

TEST(op_complex_arithmetic) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a + b * c - d / e;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(expr, nullptr);
    ASSERT_EQ(expr->type, EXPR_BINARY);
    arena_destroy(arena);
}

TEST(op_mixed_logical_bitwise) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a & b | c ^ d;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(expr, nullptr);
    ASSERT_EQ(expr->type, EXPR_BINARY);
    arena_destroy(arena);
}

TEST(op_unary_in_binary) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = -a + b;", arena, &had_error);
    ASSERT(!had_error);
    ASSERT_NE(expr, nullptr);
    ASSERT_EQ(expr->type, EXPR_BINARY);
    ASSERT_EQ(expr->as.binary.op, TOKEN_PLUS);
    ASSERT_EQ(expr->as.binary.left->type, EXPR_UNARY);
    arena_destroy(arena);
}

TEST(op_malformed_contracts) {
    const char* sources[] = {
        "let x = 1 +;",
        "let x = ** 2;",
        "let x = true ? 1;",
        "func f() { x +=; }",
        "let x = 1 <<;",
        "let x = true &&;",
        "let x = value.;",
        "let x = module::;",
        "let x = ++;",
    };
    for (const char* source : sources) {
        Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
        bool had_error = false;
        parse_source(source, arena, &had_error);
        ASSERT(had_error);
        arena_destroy(arena);
    }
}

// ============================================================================
// Main
// ============================================================================

static void run_operator_arithmetic_tests(void) {
    RUN_TEST(op_addition);
    RUN_TEST(op_subtraction);
    RUN_TEST(op_multiplication);
    RUN_TEST(op_division);
    RUN_TEST(op_modulo);
    RUN_TEST(op_power);
    RUN_TEST(op_equal);
    RUN_TEST(op_not_equal);
    RUN_TEST(op_less_than);
    RUN_TEST(op_greater_than);
    RUN_TEST(op_less_equal);
    RUN_TEST(op_greater_equal);
}

static void run_operator_logic_tests(void) {
    RUN_TEST(op_logical_and);
    RUN_TEST(op_logical_or);
    RUN_TEST(op_logical_not);
    RUN_TEST(op_bitwise_and);
    RUN_TEST(op_bitwise_or);
    RUN_TEST(op_bitwise_xor);
    RUN_TEST(op_bitwise_not);
    RUN_TEST(op_left_shift);
    RUN_TEST(op_right_shift);
    RUN_TEST(op_negate);
    RUN_TEST(op_double_negation);
    RUN_TEST(op_ternary);
    RUN_TEST(op_nested_ternary);
}

static void run_operator_assignment_tests(void) {
    RUN_TEST(op_assign);
    RUN_TEST(op_plus_assign);
    RUN_TEST(op_minus_assign);
    RUN_TEST(op_star_assign);
    RUN_TEST(op_slash_assign);
    RUN_TEST(op_modulo_assign);
    RUN_TEST(op_precedence_mul_over_add);
    RUN_TEST(op_precedence_comparison_over_logical);
    RUN_TEST(op_precedence_parentheses);
    RUN_TEST(op_chained_comparison);
}

static void run_operator_complex_tests(void) {
    RUN_TEST(op_complex_arithmetic);
    RUN_TEST(op_mixed_logical_bitwise);
    RUN_TEST(op_unary_in_binary);
    RUN_TEST(op_malformed_contracts);
}

int main(void) {
    printf("\n=== Operator Coverage Tests ===\n\n");
    run_operator_arithmetic_tests();
    run_operator_logic_tests();
    run_operator_assignment_tests();
    run_operator_complex_tests();

    printf("\n=== Operator Tests Complete ===\n");
    printf("Results: %d passed, %d failed\n", tests_passed, tests_failed);
    return tests_failed > 0 ? 1 : 0;
}
#include "vj/ast.hpp"

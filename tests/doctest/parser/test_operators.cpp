/**
 * @file test_operators.cpp
 * @brief Coverage tests for operator parsing: arithmetic, comparison, logical,
 *        bitwise, assignment, unary, ternary, range operators
 */

#include "doctest/doctest.h"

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
#include "parser/llstar_test_helpers.h"
}

template <typename Left, typename Right>
static bool test_equal(const Left& left, const Right& right) {
    return left == right;
}

static bool test_equal(ASTTokenKind left, VJTokenType right) {
    return left == ast_token_kind(right);
}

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

TEST_CASE("op_addition") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = 1 + 2;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(expr != nullptr);
    REQUIRE(test_equal(expr->type, EXPR_BINARY));
    REQUIRE(test_equal(expr->as.binary.op, TOKEN_PLUS));
    arena_destroy(arena);
}

TEST_CASE("op_subtraction") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = 10 - 3;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(expr != nullptr);
    REQUIRE(test_equal(expr->type, EXPR_BINARY));
    REQUIRE(test_equal(expr->as.binary.op, TOKEN_MINUS));
    arena_destroy(arena);
}

TEST_CASE("op_multiplication") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = 4 * 5;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(expr != nullptr);
    REQUIRE(test_equal(expr->type, EXPR_BINARY));
    REQUIRE(test_equal(expr->as.binary.op, TOKEN_STAR));
    arena_destroy(arena);
}

TEST_CASE("op_division") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = 10 / 3;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(expr != nullptr);
    REQUIRE(test_equal(expr->type, EXPR_BINARY));
    REQUIRE(test_equal(expr->as.binary.op, TOKEN_SLASH));
    arena_destroy(arena);
}

TEST_CASE("op_modulo") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = 10 % 3;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(expr != nullptr);
    REQUIRE(test_equal(expr->type, EXPR_BINARY));
    REQUIRE(test_equal(expr->as.binary.op, TOKEN_MODULO));
    arena_destroy(arena);
}

TEST_CASE("op_power") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = 2 ** 8;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(expr != nullptr);
    REQUIRE(test_equal(expr->type, EXPR_BINARY));
    REQUIRE(test_equal(expr->as.binary.op, TOKEN_POWER));
    arena_destroy(arena);
}

// ============================================================================
// Comparison Operators
// ============================================================================

TEST_CASE("op_equal") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a == b;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(expr != nullptr);
    REQUIRE(test_equal(expr->type, EXPR_BINARY));
    REQUIRE(test_equal(expr->as.binary.op, TOKEN_EQUAL));
    arena_destroy(arena);
}

TEST_CASE("op_not_equal") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a != b;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(expr != nullptr);
    REQUIRE(test_equal(expr->type, EXPR_BINARY));
    REQUIRE(test_equal(expr->as.binary.op, TOKEN_NOT_EQUAL));
    arena_destroy(arena);
}

TEST_CASE("op_less_than") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a < b;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(expr != nullptr);
    REQUIRE(test_equal(expr->type, EXPR_BINARY));
    REQUIRE(test_equal(expr->as.binary.op, TOKEN_LESS));
    arena_destroy(arena);
}

TEST_CASE("op_greater_than") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a > b;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(expr != nullptr);
    REQUIRE(test_equal(expr->type, EXPR_BINARY));
    REQUIRE(test_equal(expr->as.binary.op, TOKEN_GREATER));
    arena_destroy(arena);
}

TEST_CASE("op_less_equal") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a <= b;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(expr != nullptr);
    REQUIRE(test_equal(expr->type, EXPR_BINARY));
    REQUIRE(test_equal(expr->as.binary.op, TOKEN_LESS_EQUAL));
    arena_destroy(arena);
}

TEST_CASE("op_greater_equal") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a >= b;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(expr != nullptr);
    REQUIRE(test_equal(expr->type, EXPR_BINARY));
    REQUIRE(test_equal(expr->as.binary.op, TOKEN_GREATER_EQUAL));
    arena_destroy(arena);
}

// ============================================================================
// Logical Operators
// ============================================================================

TEST_CASE("op_logical_and") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a && b;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(expr != nullptr);
    REQUIRE(test_equal(expr->type, EXPR_BINARY));
    REQUIRE(test_equal(expr->as.binary.op, TOKEN_AND));
    arena_destroy(arena);
}

TEST_CASE("op_logical_or") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a || b;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(expr != nullptr);
    REQUIRE(test_equal(expr->type, EXPR_BINARY));
    REQUIRE(test_equal(expr->as.binary.op, TOKEN_OR));
    arena_destroy(arena);
}

TEST_CASE("op_logical_not") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = !flag;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(expr != nullptr);
    REQUIRE(test_equal(expr->type, EXPR_UNARY));
    REQUIRE(test_equal(expr->as.unary.op, TOKEN_NOT));
    REQUIRE(test_equal(expr->as.unary.prefix, true));
    arena_destroy(arena);
}

// ============================================================================
// Bitwise Operators
// ============================================================================

TEST_CASE("op_bitwise_and") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a & b;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(expr != nullptr);
    REQUIRE(test_equal(expr->type, EXPR_BINARY));
    REQUIRE(test_equal(expr->as.binary.op, TOKEN_BIT_AND));
    arena_destroy(arena);
}

TEST_CASE("op_bitwise_or") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a | b;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(expr != nullptr);
    REQUIRE(test_equal(expr->type, EXPR_BINARY));
    REQUIRE(test_equal(expr->as.binary.op, TOKEN_BIT_OR));
    arena_destroy(arena);
}

TEST_CASE("op_bitwise_xor") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a ^ b;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(expr != nullptr);
    REQUIRE(test_equal(expr->type, EXPR_BINARY));
    REQUIRE(test_equal(expr->as.binary.op, TOKEN_BIT_XOR));
    arena_destroy(arena);
}

TEST_CASE("op_bitwise_not") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = ~a;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(expr != nullptr);
    REQUIRE(test_equal(expr->type, EXPR_UNARY));
    REQUIRE(test_equal(expr->as.unary.op, TOKEN_BIT_NOT));
    arena_destroy(arena);
}

TEST_CASE("op_left_shift") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a << 2;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(expr != nullptr);
    REQUIRE(test_equal(expr->type, EXPR_BINARY));
    REQUIRE(test_equal(expr->as.binary.op, TOKEN_LEFT_SHIFT));
    arena_destroy(arena);
}

TEST_CASE("op_right_shift") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a >> 2;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(expr != nullptr);
    REQUIRE(test_equal(expr->type, EXPR_BINARY));
    REQUIRE(test_equal(expr->as.binary.op, TOKEN_RIGHT_SHIFT));
    arena_destroy(arena);
}

// ============================================================================
// Unary Operators
// ============================================================================

TEST_CASE("op_negate") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = -42;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(expr != nullptr);
    REQUIRE(test_equal(expr->type, EXPR_UNARY));
    REQUIRE(test_equal(expr->as.unary.op, TOKEN_MINUS));
    REQUIRE(test_equal(expr->as.unary.prefix, true));
    arena_destroy(arena);
}

TEST_CASE("op_double_negation") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = !!flag;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(expr != nullptr);
    REQUIRE(test_equal(expr->type, EXPR_UNARY));
    REQUIRE(test_equal(expr->as.unary.op, TOKEN_NOT));
    // Inner should also be unary
    REQUIRE(test_equal(expr->as.unary.operand->type, EXPR_UNARY));
    arena_destroy(arena);
}

// ============================================================================
// Ternary Operator
// ============================================================================

TEST_CASE("op_ternary") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a ? 1 : 2;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(expr != nullptr);
    REQUIRE(test_equal(expr->type, EXPR_TERNARY));
    REQUIRE(expr->as.ternary.condition != nullptr);
    REQUIRE(expr->as.ternary.then_expr != nullptr);
    REQUIRE(expr->as.ternary.else_expr != nullptr);
    arena_destroy(arena);
}

TEST_CASE("op_nested_ternary") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a ? b ? 1 : 2 : 3;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(expr != nullptr);
    REQUIRE(test_equal(expr->type, EXPR_TERNARY));
    // Then branch is another ternary
    REQUIRE(test_equal(expr->as.ternary.then_expr->type, EXPR_TERNARY));
    arena_destroy(arena);
}

// ============================================================================
// Assignment Operators
// ============================================================================

TEST_CASE("op_assign") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "func test() { x = 5; }";
    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTDecl const* decl = prog->declarations[0];
    ASTStmt const* body = decl->as.func.body;
    ASTStmt const* expr_stmt = body->as.block.statements[0];
    REQUIRE(test_equal(expr_stmt->type, STMT_EXPRESSION));
    ASTExpr const* expr = expr_stmt->as.expression.expr;
    REQUIRE(test_equal(expr->type, EXPR_ASSIGNMENT));
    REQUIRE(test_equal(expr->as.assign.op, TOKEN_ASSIGN));
    arena_destroy(arena);
}

TEST_CASE("op_plus_assign") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "func test() { x += 5; }";
    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTDecl const* decl = prog->declarations[0];
    ASTStmt const* body = decl->as.func.body;
    ASTStmt const* expr_stmt = body->as.block.statements[0];
    ASTExpr const* expr = expr_stmt->as.expression.expr;
    REQUIRE(test_equal(expr->type, EXPR_ASSIGNMENT));
    REQUIRE(test_equal(expr->as.assign.op, TOKEN_PLUS_ASSIGN));
    arena_destroy(arena);
}

TEST_CASE("op_minus_assign") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "func test() { x -= 3; }";
    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTDecl const* decl = prog->declarations[0];
    ASTStmt const* body = decl->as.func.body;
    ASTStmt const* expr_stmt = body->as.block.statements[0];
    ASTExpr const* expr = expr_stmt->as.expression.expr;
    REQUIRE(test_equal(expr->type, EXPR_ASSIGNMENT));
    REQUIRE(test_equal(expr->as.assign.op, TOKEN_MINUS_ASSIGN));
    arena_destroy(arena);
}

TEST_CASE("op_star_assign") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "func test() { x *= 2; }";
    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTDecl const* decl = prog->declarations[0];
    ASTStmt const* body = decl->as.func.body;
    ASTStmt const* expr_stmt = body->as.block.statements[0];
    ASTExpr const* expr = expr_stmt->as.expression.expr;
    REQUIRE(test_equal(expr->type, EXPR_ASSIGNMENT));
    REQUIRE(test_equal(expr->as.assign.op, TOKEN_STAR_ASSIGN));
    arena_destroy(arena);
}

TEST_CASE("op_slash_assign") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "func test() { x /= 4; }";
    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTDecl const* decl = prog->declarations[0];
    ASTStmt const* body = decl->as.func.body;
    ASTStmt const* expr_stmt = body->as.block.statements[0];
    ASTExpr const* expr = expr_stmt->as.expression.expr;
    REQUIRE(test_equal(expr->type, EXPR_ASSIGNMENT));
    REQUIRE(test_equal(expr->as.assign.op, TOKEN_SLASH_ASSIGN));
    arena_destroy(arena);
}

TEST_CASE("op_modulo_assign") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    const char* source = "func test() { x %= 3; }";
    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTDecl const* decl = prog->declarations[0];
    ASTStmt const* body = decl->as.func.body;
    ASTStmt const* expr_stmt = body->as.block.statements[0];
    ASTExpr const* expr = expr_stmt->as.expression.expr;
    REQUIRE(test_equal(expr->type, EXPR_ASSIGNMENT));
    REQUIRE(test_equal(expr->as.assign.op, TOKEN_MODULO_ASSIGN));
    arena_destroy(arena);
}

// ============================================================================
// Operator Precedence
// ============================================================================

TEST_CASE("op_precedence_mul_over_add") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    // 1 + 2 * 3 should parse as 1 + (2 * 3)
    ASTExpr const* expr = parse_expr_from_var("let x = 1 + 2 * 3;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(expr != nullptr);
    REQUIRE(test_equal(expr->type, EXPR_BINARY));
    REQUIRE(test_equal(expr->as.binary.op, TOKEN_PLUS));
    // Right side should be multiplication
    REQUIRE(test_equal(expr->as.binary.right->type, EXPR_BINARY));
    REQUIRE(test_equal(expr->as.binary.right->as.binary.op, TOKEN_STAR));
    arena_destroy(arena);
}

TEST_CASE("op_precedence_comparison_over_logical") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    // a < b && c > d => (a < b) && (c > d)
    ASTExpr const* expr = parse_expr_from_var("let x = a < b && c > d;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(expr != nullptr);
    REQUIRE(test_equal(expr->type, EXPR_BINARY));
    REQUIRE(test_equal(expr->as.binary.op, TOKEN_AND));
    REQUIRE(test_equal(expr->as.binary.left->type, EXPR_BINARY));
    REQUIRE(test_equal(expr->as.binary.left->as.binary.op, TOKEN_LESS));
    REQUIRE(test_equal(expr->as.binary.right->type, EXPR_BINARY));
    REQUIRE(test_equal(expr->as.binary.right->as.binary.op, TOKEN_GREATER));
    arena_destroy(arena);
}

TEST_CASE("op_precedence_parentheses") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    // (1 + 2) * 3 should parse as (1 + 2) * 3
    ASTExpr const* expr = parse_expr_from_var("let x = (1 + 2) * 3;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(expr != nullptr);
    REQUIRE(test_equal(expr->type, EXPR_BINARY));
    REQUIRE(test_equal(expr->as.binary.op, TOKEN_STAR));
    // Left side should be grouping containing addition
    arena_destroy(arena);
}

TEST_CASE("op_chained_comparison") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a == b && c != d;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(expr != nullptr);
    REQUIRE(test_equal(expr->type, EXPR_BINARY));
    REQUIRE(test_equal(expr->as.binary.op, TOKEN_AND));
    arena_destroy(arena);
}

// ============================================================================
// Complex Expressions
// ============================================================================

TEST_CASE("op_complex_arithmetic") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a + b * c - d / e;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(expr != nullptr);
    REQUIRE(test_equal(expr->type, EXPR_BINARY));
    arena_destroy(arena);
}

TEST_CASE("op_mixed_logical_bitwise") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = a & b | c ^ d;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(expr != nullptr);
    REQUIRE(test_equal(expr->type, EXPR_BINARY));
    arena_destroy(arena);
}

TEST_CASE("op_unary_in_binary") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTExpr const* expr = parse_expr_from_var("let x = -a + b;", arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(expr != nullptr);
    REQUIRE(test_equal(expr->type, EXPR_BINARY));
    REQUIRE(test_equal(expr->as.binary.op, TOKEN_PLUS));
    REQUIRE(test_equal(expr->as.binary.left->type, EXPR_UNARY));
    arena_destroy(arena);
}

TEST_CASE("op_malformed_contracts") {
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
        REQUIRE(had_error);
        arena_destroy(arena);
    }
}

#include "vj/ast.hpp"

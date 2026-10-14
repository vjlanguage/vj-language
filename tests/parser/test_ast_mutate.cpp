/**
 * @file test_ast_mutate.cpp
 * @brief Unit tests for AST mutation utilities
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 */

#include "vj/token.hpp"
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#include "vj/ast_mutate.hpp"
using enum ASTMutateResult;
#include "vj/arena.hpp"
extern "C" {
#include "llstar_test_helpers.h"
}

#include <cstdio>
#include <cstring>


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
    if (static_cast<bool>(cond) == false) { \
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

static Location make_loc(size_t line, size_t col, size_t offset) {
    Location loc = {line, col, offset};
    return loc;
}

// ============================================================================
// Result String Tests
// ============================================================================

TEST(mutate_result_str) {
    ASSERT(strcmp(ast_mutate_result_str(AST_MUTATE_OK), "OK") == 0);
    ASSERT(strcmp(ast_mutate_result_str(AST_MUTATE_NULL_NODE), "NULL node") == 0);
    ASSERT(strcmp(ast_mutate_result_str(AST_MUTATE_INVALID_TYPE), "Invalid node type") == 0);
    ASSERT(strcmp(ast_mutate_result_str(AST_MUTATE_OUT_OF_BOUNDS), "Index out of bounds") == 0);
    ASSERT(strcmp(ast_mutate_result_str(AST_MUTATE_ALLOC_FAILED), "Allocation failed") == 0);
    return true;
}

// ============================================================================
// Null Safety Tests
// ============================================================================

TEST(mutate_binary_left_null) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* new_left = ast_integer_lit(&arena, 42, make_loc(1, 1, 0));
    ASSERT_EQ(ast_mutate_binary_left(nullptr, new_left), AST_MUTATE_NULL_NODE);

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_binary_left_wrong_type) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* expr = ast_integer_lit(&arena, 42, make_loc(1, 1, 0));
    ASTExpr* new_left = ast_integer_lit(&arena, 10, make_loc(1, 1, 0));
    ASSERT_EQ(ast_mutate_binary_left(expr, new_left), AST_MUTATE_INVALID_TYPE);

    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Expression Mutation Tests
// ============================================================================

TEST(mutate_binary_left) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* left = ast_integer_lit(&arena, 10, make_loc(1, 1, 0));
    ASTExpr* right = ast_integer_lit(&arena, 20, make_loc(1, 5, 4));
    ASTExpr* binary = ast_binary_expr(&arena, left, TOKEN_PLUS, right, make_loc(1, 1, 0));

    ASTExpr* new_left = ast_integer_lit(&arena, 99, make_loc(1, 1, 0));
    ASSERT_EQ(ast_mutate_binary_left(binary, new_left), AST_MUTATE_OK);
    ASSERT_EQ(binary->as.binary.left->as.integer_lit.value, 99);

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_binary_right) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* left = ast_integer_lit(&arena, 10, make_loc(1, 1, 0));
    ASTExpr* right = ast_integer_lit(&arena, 20, make_loc(1, 5, 4));
    ASTExpr* binary = ast_binary_expr(&arena, left, TOKEN_PLUS, right, make_loc(1, 1, 0));

    ASTExpr* new_right = ast_integer_lit(&arena, 77, make_loc(1, 5, 4));
    ASSERT_EQ(ast_mutate_binary_right(binary, new_right), AST_MUTATE_OK);
    ASSERT_EQ(binary->as.binary.right->as.integer_lit.value, 77);

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_binary_op) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* left = ast_integer_lit(&arena, 10, make_loc(1, 1, 0));
    ASTExpr* right = ast_integer_lit(&arena, 20, make_loc(1, 5, 4));
    ASTExpr* binary = ast_binary_expr(&arena, left, TOKEN_PLUS, right, make_loc(1, 1, 0));

    ASSERT_EQ(ast_mutate_binary_op(binary, TOKEN_MINUS), AST_MUTATE_OK);
    ASSERT_EQ(binary->as.binary.op, ast_token_kind(TOKEN_MINUS));

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_unary_operand) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* operand = ast_integer_lit(&arena, 42, make_loc(1, 2, 1));
    ASTExpr* unary = ast_unary_expr(&arena, TOKEN_MINUS, operand, true, make_loc(1, 1, 0));

    ASTExpr* new_operand = ast_integer_lit(&arena, 100, make_loc(1, 2, 1));
    ASSERT_EQ(ast_mutate_unary_operand(unary, new_operand), AST_MUTATE_OK);
    ASSERT_EQ(unary->as.unary.operand->as.integer_lit.value, 100);

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_unary_op) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* operand = ast_bool_lit(&arena, true, make_loc(1, 2, 1));
    ASTExpr* unary = ast_unary_expr(&arena, TOKEN_NOT, operand, true, make_loc(1, 1, 0));

    ASSERT_EQ(ast_mutate_unary_op(unary, TOKEN_MINUS), AST_MUTATE_OK);
    ASSERT_EQ(unary->as.unary.op, ast_token_kind(TOKEN_MINUS));

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_grouping_inner) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* inner = ast_integer_lit(&arena, 42, make_loc(1, 2, 1));
    ASTExpr* grouping = ast_grouping_expr(&arena, inner, make_loc(1, 1, 0));

    ASTExpr* new_inner = ast_identifier(&arena, "x", 1, make_loc(1, 2, 1));
    ASSERT_EQ(ast_mutate_grouping_inner(grouping, new_inner), AST_MUTATE_OK);
    ASSERT_EQ(grouping->as.grouping.expr->type, EXPR_IDENTIFIER);

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_call_arg) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* callee = ast_identifier(&arena, "foo", 3, make_loc(1, 1, 0));
    ASTExpr** args = static_cast<ASTExpr**>(arena_alloc(&arena, 2 * sizeof(ASTExpr*)));
    args[0] = ast_integer_lit(&arena, 1, make_loc(1, 5, 4));
    args[1] = ast_integer_lit(&arena, 2, make_loc(1, 7, 6));
    ASTExpr* call = ast_call_expr(&arena, callee, args, 2, make_loc(1, 1, 0));

    ASTExpr* new_arg = ast_integer_lit(&arena, 99, make_loc(1, 5, 4));
    ASSERT_EQ(ast_mutate_call_arg(call, 0, new_arg), AST_MUTATE_OK);
    ASSERT_EQ(call->as.call.arguments[0]->as.integer_lit.value, 99);

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_call_arg_out_of_bounds) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* callee = ast_identifier(&arena, "foo", 3, make_loc(1, 1, 0));
    ASTExpr* call = ast_call_expr(&arena, callee, nullptr, 0, make_loc(1, 1, 0));

    ASTExpr* new_arg = ast_integer_lit(&arena, 99, make_loc(1, 5, 4));
    ASSERT_EQ(ast_mutate_call_arg(call, 0, new_arg), AST_MUTATE_OUT_OF_BOUNDS);

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_call_callee) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* callee = ast_identifier(&arena, "foo", 3, make_loc(1, 1, 0));
    ASTExpr* call = ast_call_expr(&arena, callee, nullptr, 0, make_loc(1, 1, 0));

    ASTExpr* new_callee = ast_identifier(&arena, "bar", 3, make_loc(1, 1, 0));
    ASSERT_EQ(ast_mutate_call_callee(call, new_callee), AST_MUTATE_OK);
    ASSERT(strncmp(call->as.call.callee->as.identifier.name, "bar", 3) == 0);

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_array_element) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr** elements = static_cast<ASTExpr**>(arena_alloc(&arena, 3 * sizeof(ASTExpr*)));
    elements[0] = ast_integer_lit(&arena, 1, make_loc(1, 2, 1));
    elements[1] = ast_integer_lit(&arena, 2, make_loc(1, 5, 4));
    elements[2] = ast_integer_lit(&arena, 3, make_loc(1, 8, 7));
    ASTExpr* array = ast_array_lit(&arena, elements, 3, make_loc(1, 1, 0));

    ASTExpr* new_elem = ast_integer_lit(&arena, 42, make_loc(1, 5, 4));
    ASSERT_EQ(ast_mutate_array_element(array, 1, new_elem), AST_MUTATE_OK);
    ASSERT_EQ(array->as.array.elements[1]->as.integer_lit.value, 42);

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_array_element_out_of_bounds) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* array = ast_array_lit(&arena, nullptr, 0, make_loc(1, 1, 0));
    ASTExpr* new_elem = ast_integer_lit(&arena, 42, make_loc(1, 1, 0));
    ASSERT_EQ(ast_mutate_array_element(array, 0, new_elem), AST_MUTATE_OUT_OF_BOUNDS);

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_integer_value) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* expr = ast_integer_lit(&arena, 42, make_loc(1, 1, 0));
    ASSERT_EQ(ast_mutate_integer_value(expr, 999), AST_MUTATE_OK);
    ASSERT_EQ(expr->as.integer_lit.value, 999);

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_float_value) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* expr = ast_float_lit(&arena, 3.14, make_loc(1, 1, 0));
    ASSERT_EQ(ast_mutate_float_value(expr, 2.71), AST_MUTATE_OK);
    ASSERT(expr->as.float_lit.value > 2.70 && expr->as.float_lit.value < 2.72);

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_bool_value) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* expr = ast_bool_lit(&arena, true, make_loc(1, 1, 0));
    ASSERT_EQ(ast_mutate_bool_value(expr, false), AST_MUTATE_OK);
    ASSERT_FALSE(expr->as.bool_lit.value);

    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Statement Mutation Tests
// ============================================================================

TEST(mutate_expr_stmt) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* expr = ast_integer_lit(&arena, 42, make_loc(1, 1, 0));
    ASTStmt* stmt = ast_expr_stmt(&arena, expr, make_loc(1, 1, 0));

    ASTExpr* new_expr = ast_identifier(&arena, "x", 1, make_loc(1, 1, 0));
    ASSERT_EQ(ast_mutate_expr_stmt(stmt, new_expr), AST_MUTATE_OK);
    ASSERT_EQ(stmt->as.expression.expr->type, EXPR_IDENTIFIER);

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_block_stmt) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTStmt** stmts = static_cast<ASTStmt**>(arena_alloc(&arena, 2 * sizeof(ASTStmt*)));
    stmts[0] = ast_empty_stmt(&arena, make_loc(1, 1, 0));
    stmts[1] = ast_empty_stmt(&arena, make_loc(2, 1, 2));
    ASTStmt* block = ast_block_stmt(&arena, stmts, 2, make_loc(1, 1, 0));

    ASTExpr* expr = ast_integer_lit(&arena, 42, make_loc(1, 1, 0));
    ASTStmt* new_stmt = ast_expr_stmt(&arena, expr, make_loc(1, 1, 0));
    ASSERT_EQ(ast_mutate_block_stmt(block, 0, new_stmt), AST_MUTATE_OK);
    ASSERT_EQ(block->as.block.statements[0]->type, STMT_EXPRESSION);

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_block_stmt_out_of_bounds) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTStmt* block = ast_block_stmt(&arena, nullptr, 0, make_loc(1, 1, 0));
    ASTStmt* new_stmt = ast_empty_stmt(&arena, make_loc(1, 1, 0));
    ASSERT_EQ(ast_mutate_block_stmt(block, 0, new_stmt), AST_MUTATE_OUT_OF_BOUNDS);

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_block_insert) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTStmt** stmts = static_cast<ASTStmt**>(arena_alloc(&arena, 2 * sizeof(ASTStmt*)));
    stmts[0] = ast_empty_stmt(&arena, make_loc(1, 1, 0));
    stmts[1] = ast_empty_stmt(&arena, make_loc(2, 1, 2));
    ASTStmt* block = ast_block_stmt(&arena, stmts, 2, make_loc(1, 1, 0));

    ASTExpr* expr = ast_integer_lit(&arena, 42, make_loc(1, 1, 0));
    ASTStmt* new_stmt = ast_expr_stmt(&arena, expr, make_loc(1, 1, 0));
    ASSERT_EQ(ast_mutate_block_insert(&arena, block, 1, new_stmt), AST_MUTATE_OK);
    ASSERT_EQ(block->as.block.count, 3);
    ASSERT_EQ(block->as.block.statements[1]->type, STMT_EXPRESSION);

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_block_insert_at_end) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTStmt** stmts = static_cast<ASTStmt**>(arena_alloc(&arena, 1 * sizeof(ASTStmt*)));
    stmts[0] = ast_empty_stmt(&arena, make_loc(1, 1, 0));
    ASTStmt* block = ast_block_stmt(&arena, stmts, 1, make_loc(1, 1, 0));

    ASTStmt* new_stmt = ast_break_stmt(&arena, make_loc(2, 1, 2));
    ASSERT_EQ(ast_mutate_block_insert(&arena, block, 1, new_stmt), AST_MUTATE_OK);
    ASSERT_EQ(block->as.block.count, 2);
    ASSERT_EQ(block->as.block.statements[1]->type, STMT_BREAK);

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_block_remove) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTStmt** stmts = static_cast<ASTStmt**>(arena_alloc(&arena, 3 * sizeof(ASTStmt*)));
    stmts[0] = ast_empty_stmt(&arena, make_loc(1, 1, 0));
    stmts[1] = ast_break_stmt(&arena, make_loc(2, 1, 2));
    stmts[2] = ast_continue_stmt(&arena, make_loc(3, 1, 4));
    ASTStmt* block = ast_block_stmt(&arena, stmts, 3, make_loc(1, 1, 0));

    ASSERT_EQ(ast_mutate_block_remove(block, 1), AST_MUTATE_OK);
    ASSERT_EQ(block->as.block.count, 2);
    ASSERT_EQ(block->as.block.statements[0]->type, STMT_EMPTY);
    ASSERT_EQ(block->as.block.statements[1]->type, STMT_CONTINUE);

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_block_append) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTStmt* block = ast_block_stmt(&arena, nullptr, 0, make_loc(1, 1, 0));

    ASTStmt* new_stmt = ast_break_stmt(&arena, make_loc(2, 1, 2));
    ASSERT_EQ(ast_mutate_block_append(&arena, block, new_stmt), AST_MUTATE_OK);
    ASSERT_EQ(block->as.block.count, 1);
    ASSERT_EQ(block->as.block.statements[0]->type, STMT_BREAK);

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_if_condition) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* cond = ast_bool_lit(&arena, true, make_loc(1, 4, 3));
    ASTStmt* then_br = ast_empty_stmt(&arena, make_loc(1, 10, 9));
    ASTStmt* if_stmt = ast_if_stmt(&arena, cond, then_br, nullptr, make_loc(1, 1, 0));

    ASTExpr* new_cond = ast_bool_lit(&arena, false, make_loc(1, 4, 3));
    ASSERT_EQ(ast_mutate_if_condition(if_stmt, new_cond), AST_MUTATE_OK);
    ASSERT_FALSE(if_stmt->as.if_stmt.condition->as.bool_lit.value);

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_if_then) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* cond = ast_bool_lit(&arena, true, make_loc(1, 4, 3));
    ASTStmt* then_br = ast_empty_stmt(&arena, make_loc(1, 10, 9));
    ASTStmt* if_stmt = ast_if_stmt(&arena, cond, then_br, nullptr, make_loc(1, 1, 0));

    ASTStmt* new_then = ast_break_stmt(&arena, make_loc(1, 10, 9));
    ASSERT_EQ(ast_mutate_if_then(if_stmt, new_then), AST_MUTATE_OK);
    ASSERT_EQ(if_stmt->as.if_stmt.then_branch->type, STMT_BREAK);

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_if_else) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* cond = ast_bool_lit(&arena, true, make_loc(1, 4, 3));
    ASTStmt* then_br = ast_empty_stmt(&arena, make_loc(1, 10, 9));
    ASTStmt* if_stmt = ast_if_stmt(&arena, cond, then_br, nullptr, make_loc(1, 1, 0));

    ASTStmt* new_else = ast_continue_stmt(&arena, make_loc(2, 1, 15));
    ASSERT_EQ(ast_mutate_if_else(if_stmt, new_else), AST_MUTATE_OK);
    ASSERT_NE(if_stmt->as.if_stmt.else_branch, nullptr);
    ASSERT_EQ(if_stmt->as.if_stmt.else_branch->type, STMT_CONTINUE);

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_while_condition) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* cond = ast_bool_lit(&arena, true, make_loc(1, 7, 6));
    ASTStmt* body = ast_empty_stmt(&arena, make_loc(1, 13, 12));
    ASTStmt* while_stmt = ast_while_stmt(&arena, cond, body, make_loc(1, 1, 0));

    ASTExpr* new_cond = ast_identifier(&arena, "done", 4, make_loc(1, 7, 6));
    ASSERT_EQ(ast_mutate_while_condition(while_stmt, new_cond), AST_MUTATE_OK);
    ASSERT_EQ(while_stmt->as.while_stmt.condition->type, EXPR_IDENTIFIER);

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_while_body) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* cond = ast_bool_lit(&arena, true, make_loc(1, 7, 6));
    ASTStmt* body = ast_empty_stmt(&arena, make_loc(1, 13, 12));
    ASTStmt* while_stmt = ast_while_stmt(&arena, cond, body, make_loc(1, 1, 0));

    ASTStmt* new_body = ast_break_stmt(&arena, make_loc(1, 13, 12));
    ASSERT_EQ(ast_mutate_while_body(while_stmt, new_body), AST_MUTATE_OK);
    ASSERT_EQ(while_stmt->as.while_stmt.body->type, STMT_BREAK);

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_return_value) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* value = ast_integer_lit(&arena, 42, make_loc(1, 8, 7));
    ASTStmt* ret = ast_return_stmt(&arena, value, make_loc(1, 1, 0));

    ASTExpr* new_value = ast_null_lit(&arena, make_loc(1, 8, 7));
    ASSERT_EQ(ast_mutate_return_value(ret, new_value), AST_MUTATE_OK);
    ASSERT_EQ(ret->as.return_stmt.value->type, EXPR_NULL);

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_return_value_to_null) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* value = ast_integer_lit(&arena, 42, make_loc(1, 8, 7));
    ASTStmt* ret = ast_return_stmt(&arena, value, make_loc(1, 1, 0));

    ASSERT_EQ(ast_mutate_return_value(ret, nullptr), AST_MUTATE_OK);
    ASSERT_EQ(ret->as.return_stmt.value, nullptr);

    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Declaration Mutation Tests
// ============================================================================

TEST(mutate_var_init) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* init = ast_integer_lit(&arena, 42, make_loc(1, 9, 8));
    ASTDecl* var = ast_var_decl(&arena, "x", 1, init, false, make_loc(1, 1, 0));

    ASTExpr* new_init = ast_string_lit(&arena, "hello", 5, make_loc(1, 9, 8));
    ASSERT_EQ(ast_mutate_var_init(var, new_init), AST_MUTATE_OK);
    ASSERT_EQ(var->as.var.initializer->type, EXPR_STRING);

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_var_init_to_null) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* init = ast_integer_lit(&arena, 42, make_loc(1, 9, 8));
    ASTDecl* var = ast_var_decl(&arena, "x", 1, init, false, make_loc(1, 1, 0));

    ASSERT_EQ(ast_mutate_var_init(var, nullptr), AST_MUTATE_OK);
    ASSERT_EQ(var->as.var.initializer, nullptr);

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_func_body) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTStmt* body = ast_block_stmt(&arena, nullptr, 0, make_loc(1, 15, 14));
    ASTDecl* func = ast_func_decl(&arena, "test", 4, nullptr, 0, body, nullptr, 0, false, false, TOKEN_ERROR, nullptr, 0, make_loc(1, 1, 0));

    ASTExpr* ret_val = ast_integer_lit(&arena, 0, make_loc(2, 10, 25));
    ASTStmt* ret = ast_return_stmt(&arena, ret_val, make_loc(2, 3, 18));
    ASTStmt** new_stmts = static_cast<ASTStmt**>(arena_alloc(&arena, sizeof(ASTStmt*)));
    new_stmts[0] = ret;
    ASTStmt* new_body = ast_block_stmt(&arena, new_stmts, 1, make_loc(1, 15, 14));

    ASSERT_EQ(ast_mutate_func_body(func, new_body), AST_MUTATE_OK);
    ASSERT_EQ(func->as.func.body->as.block.count, 1);

    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Expression Transformation Tests
// ============================================================================

TEST(wrap_in_grouping) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* expr = ast_integer_lit(&arena, 42, make_loc(1, 1, 0));
    ASTExpr const* original = expr;

    ASSERT_EQ(ast_wrap_in_grouping(&arena, &expr), AST_MUTATE_OK);
    ASSERT_EQ(expr->type, EXPR_GROUPING);
    ASSERT_EQ(expr->as.grouping.expr, original);

    arena_destroy_contents(&arena);
    return true;
}

TEST(wrap_in_grouping_null) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* expr = nullptr;
    ASSERT_EQ(ast_wrap_in_grouping(&arena, &expr), AST_MUTATE_NULL_NODE);

    ASSERT_EQ(ast_wrap_in_grouping(&arena, nullptr), AST_MUTATE_NULL_NODE);
    ASSERT_EQ(ast_wrap_in_grouping(nullptr, &expr), AST_MUTATE_NULL_NODE);

    arena_destroy_contents(&arena);
    return true;
}

TEST(unwrap_grouping) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* inner = ast_integer_lit(&arena, 42, make_loc(1, 2, 1));
    ASTExpr* grouping = ast_grouping_expr(&arena, inner, make_loc(1, 1, 0));

    ASSERT_EQ(ast_unwrap_grouping(&grouping), AST_MUTATE_OK);
    ASSERT_EQ(grouping->type, EXPR_INTEGER);
    ASSERT_EQ(grouping->as.integer_lit.value, 42);

    arena_destroy_contents(&arena);
    return true;
}

TEST(unwrap_grouping_not_grouping) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* expr = ast_integer_lit(&arena, 42, make_loc(1, 1, 0));
    ASSERT_EQ(ast_unwrap_grouping(&expr), AST_MUTATE_INVALID_TYPE);

    arena_destroy_contents(&arena);
    return true;
}

TEST(negate_expr) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* expr = ast_bool_lit(&arena, true, make_loc(1, 1, 0));

    ASSERT_EQ(ast_negate_expr(&arena, &expr), AST_MUTATE_OK);
    ASSERT_EQ(expr->type, EXPR_UNARY);
    ASSERT_EQ(expr->as.unary.op, ast_token_kind(TOKEN_NOT));
    ASSERT_EQ(expr->as.unary.operand->type, EXPR_BOOL);

    arena_destroy_contents(&arena);
    return true;
}

TEST(negate_binary_op_equal) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* left = ast_integer_lit(&arena, 1, make_loc(1, 1, 0));
    ASTExpr* right = ast_integer_lit(&arena, 2, make_loc(1, 5, 4));
    ASTExpr* binary = ast_binary_expr(&arena, left, TOKEN_EQUAL, right, make_loc(1, 1, 0));

    ASSERT_EQ(ast_negate_binary_op(binary), AST_MUTATE_OK);
    ASSERT_EQ(binary->as.binary.op, ast_token_kind(TOKEN_NOT_EQUAL));

    arena_destroy_contents(&arena);
    return true;
}

TEST(negate_binary_op_not_equal) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* left = ast_integer_lit(&arena, 1, make_loc(1, 1, 0));
    ASTExpr* right = ast_integer_lit(&arena, 2, make_loc(1, 5, 4));
    ASTExpr* binary = ast_binary_expr(&arena, left, TOKEN_NOT_EQUAL, right, make_loc(1, 1, 0));

    ASSERT_EQ(ast_negate_binary_op(binary), AST_MUTATE_OK);
    ASSERT_EQ(binary->as.binary.op, ast_token_kind(TOKEN_EQUAL));

    arena_destroy_contents(&arena);
    return true;
}

TEST(negate_binary_op_comparison) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* left = ast_integer_lit(&arena, 1, make_loc(1, 1, 0));
    ASTExpr* right = ast_integer_lit(&arena, 2, make_loc(1, 5, 4));

    // Test < becomes >=
    ASTExpr* less = ast_binary_expr(&arena, left, TOKEN_LESS, right, make_loc(1, 1, 0));
    ASSERT_EQ(ast_negate_binary_op(less), AST_MUTATE_OK);
    ASSERT_EQ(less->as.binary.op, ast_token_kind(TOKEN_GREATER_EQUAL));

    // Test > becomes <=
    ASTExpr* greater = ast_binary_expr(&arena, left, TOKEN_GREATER, right, make_loc(1, 1, 0));
    ASSERT_EQ(ast_negate_binary_op(greater), AST_MUTATE_OK);
    ASSERT_EQ(greater->as.binary.op, ast_token_kind(TOKEN_LESS_EQUAL));

    arena_destroy_contents(&arena);
    return true;
}

TEST(negate_binary_op_invalid) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* left = ast_integer_lit(&arena, 1, make_loc(1, 1, 0));
    ASTExpr* right = ast_integer_lit(&arena, 2, make_loc(1, 5, 4));
    ASTExpr* binary = ast_binary_expr(&arena, left, TOKEN_PLUS, right, make_loc(1, 1, 0));

    ASSERT_EQ(ast_negate_binary_op(binary), AST_MUTATE_INVALID_TYPE);

    arena_destroy_contents(&arena);
    return true;
}

TEST(swap_binary_operands) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* left = ast_integer_lit(&arena, 1, make_loc(1, 1, 0));
    ASTExpr* right = ast_integer_lit(&arena, 2, make_loc(1, 5, 4));
    ASTExpr* binary = ast_binary_expr(&arena, left, TOKEN_PLUS, right, make_loc(1, 1, 0));

    ASSERT_EQ(ast_swap_binary_operands(binary), AST_MUTATE_OK);
    ASSERT_EQ(binary->as.binary.left->as.integer_lit.value, 2);
    ASSERT_EQ(binary->as.binary.right->as.integer_lit.value, 1);

    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Location Mutation Tests
// ============================================================================

TEST(mutate_expr_location) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTExpr* expr = ast_integer_lit(&arena, 42, make_loc(1, 1, 0));
    Location const new_loc = make_loc(5, 10, 50);

    ASSERT_EQ(ast_mutate_expr_location(expr, new_loc), AST_MUTATE_OK);
    ASSERT_EQ(expr->location.line, 5);
    ASSERT_EQ(expr->location.column, 10);
    ASSERT_EQ(expr->location.offset, 50);

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_stmt_location) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTStmt* stmt = ast_empty_stmt(&arena, make_loc(1, 1, 0));
    Location const new_loc = make_loc(10, 20, 100);

    ASSERT_EQ(ast_mutate_stmt_location(stmt, new_loc), AST_MUTATE_OK);
    ASSERT_EQ(stmt->location.line, 10);
    ASSERT_EQ(stmt->location.column, 20);
    ASSERT_EQ(stmt->location.offset, 100);

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_decl_location) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTDecl* decl = ast_var_decl(&arena, "x", 1, nullptr, false, make_loc(1, 1, 0));
    Location const new_loc = make_loc(15, 5, 200);

    ASSERT_EQ(ast_mutate_decl_location(decl, new_loc), AST_MUTATE_OK);
    ASSERT_EQ(decl->location.line, 15);
    ASSERT_EQ(decl->location.column, 5);
    ASSERT_EQ(decl->location.offset, 200);

    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Integration Tests (with parsed code)
// ============================================================================

TEST(mutate_parsed_binary) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTProgram const* prog = parse_source("1 + 2", &arena);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->stmt_count, 1);

    ASTExpr* expr = prog->statements[0]->as.expression.expr;
    ASSERT_EQ(expr->type, EXPR_BINARY);

    // Change operator from + to *
    ASSERT_EQ(ast_mutate_binary_op(expr, TOKEN_STAR), AST_MUTATE_OK);
    ASSERT_EQ(expr->as.binary.op, ast_token_kind(TOKEN_STAR));

    // Change right operand value
    ASSERT_EQ(ast_mutate_integer_value(expr->as.binary.right, 10), AST_MUTATE_OK);
    ASSERT_EQ(expr->as.binary.right->as.integer_lit.value, 10);

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_parsed_if) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTProgram const* prog = parse_source("if (true) { }", &arena);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->stmt_count, 1);

    ASTStmt* if_stmt = prog->statements[0];
    ASSERT_EQ(if_stmt->type, STMT_IF);

    // Change condition
    ASTExpr* new_cond = ast_bool_lit(&arena, false, if_stmt->as.if_stmt.condition->location);
    ASSERT_EQ(ast_mutate_if_condition(if_stmt, new_cond), AST_MUTATE_OK);
    ASSERT_FALSE(if_stmt->as.if_stmt.condition->as.bool_lit.value);

    // Add else branch
    ASTStmt* else_branch = ast_break_stmt(&arena, make_loc(1, 20, 19));
    ASSERT_EQ(ast_mutate_if_else(if_stmt, else_branch), AST_MUTATE_OK);
    ASSERT_NE(if_stmt->as.if_stmt.else_branch, nullptr);

    arena_destroy_contents(&arena);
    return true;
}

TEST(mutate_parsed_block_insert_remove) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTProgram const* prog = parse_source("{ a; b; c; }", &arena);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->stmt_count, 1);

    ASTStmt* block = prog->statements[0];
    ASSERT_EQ(block->type, STMT_BLOCK);
    ASSERT_EQ(block->as.block.count, 3);

    // Insert a statement at position 1
    ASTStmt* new_stmt = ast_break_stmt(&arena, make_loc(1, 5, 4));
    ASSERT_EQ(ast_mutate_block_insert(&arena, block, 1, new_stmt), AST_MUTATE_OK);
    ASSERT_EQ(block->as.block.count, 4);
    ASSERT_EQ(block->as.block.statements[1]->type, STMT_BREAK);

    // Remove the inserted statement
    ASSERT_EQ(ast_mutate_block_remove(block, 1), AST_MUTATE_OK);
    ASSERT_EQ(block->as.block.count, 3);

    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Main
// ============================================================================

static void run_ast_mutate_expression_core_tests(void) {
    printf("Expression Mutation Tests:\n");
    RUN_TEST(mutate_binary_left); RUN_TEST(mutate_binary_right); RUN_TEST(mutate_binary_op);
    RUN_TEST(mutate_unary_operand); RUN_TEST(mutate_unary_op); RUN_TEST(mutate_grouping_inner);
    RUN_TEST(mutate_call_arg); RUN_TEST(mutate_call_arg_out_of_bounds); RUN_TEST(mutate_call_callee);
}

static void run_ast_mutate_expression_value_tests(void) {
    RUN_TEST(mutate_array_element); RUN_TEST(mutate_array_element_out_of_bounds);
    RUN_TEST(mutate_integer_value); RUN_TEST(mutate_float_value); RUN_TEST(mutate_bool_value);
}

static void run_ast_mutate_statement_core_tests(void) {
    printf("\nStatement Mutation Tests:\n");
    RUN_TEST(mutate_expr_stmt); RUN_TEST(mutate_block_stmt); RUN_TEST(mutate_block_stmt_out_of_bounds);
    RUN_TEST(mutate_block_insert); RUN_TEST(mutate_block_insert_at_end); RUN_TEST(mutate_block_remove);
    RUN_TEST(mutate_block_append); RUN_TEST(mutate_if_condition); RUN_TEST(mutate_if_then);
}

static void run_ast_mutate_statement_control_tests(void) {
    RUN_TEST(mutate_if_else); RUN_TEST(mutate_while_condition); RUN_TEST(mutate_while_body);
    RUN_TEST(mutate_return_value); RUN_TEST(mutate_return_value_to_null);
}

static void run_ast_mutate_declaration_tests(void) {
    printf("\nDeclaration Mutation Tests:\n");
    RUN_TEST(mutate_var_init); RUN_TEST(mutate_var_init_to_null); RUN_TEST(mutate_func_body);
}

static void run_ast_mutate_transform_tests(void) {
    printf("\nExpression Transformation Tests:\n");
    RUN_TEST(wrap_in_grouping); RUN_TEST(wrap_in_grouping_null); RUN_TEST(unwrap_grouping);
    RUN_TEST(unwrap_grouping_not_grouping); RUN_TEST(negate_expr); RUN_TEST(negate_binary_op_equal);
    RUN_TEST(negate_binary_op_not_equal); RUN_TEST(negate_binary_op_comparison);
    RUN_TEST(negate_binary_op_invalid); RUN_TEST(swap_binary_operands);
}

static void run_ast_mutate_integration_tests(void) {
    printf("\nLocation Mutation Tests:\n");
    RUN_TEST(mutate_expr_location); RUN_TEST(mutate_stmt_location); RUN_TEST(mutate_decl_location);
    printf("\nIntegration Tests:\n");
    RUN_TEST(mutate_parsed_binary); RUN_TEST(mutate_parsed_if); RUN_TEST(mutate_parsed_block_insert_remove);
}

int main(void) {
    printf("Running AST Mutation Tests\n");
    printf("==========================\n\n");

    printf("Result String Tests:\n");
    RUN_TEST(mutate_result_str);

    printf("\nNull Safety Tests:\n");
    RUN_TEST(mutate_binary_left_null);
    RUN_TEST(mutate_binary_left_wrong_type);

    run_ast_mutate_expression_core_tests();
    run_ast_mutate_expression_value_tests();
    run_ast_mutate_statement_core_tests();
    run_ast_mutate_statement_control_tests();
    run_ast_mutate_declaration_tests();
    run_ast_mutate_transform_tests();
    run_ast_mutate_integration_tests();

    printf("\n==========================\n");
    printf("Tests passed: %d\n", tests_passed);
    printf("Tests failed: %d\n", tests_failed);
    printf("Total: %d\n", tests_passed + tests_failed);

    return tests_failed > 0 ? 1 : 0;
}
#include "vj/ast.hpp"

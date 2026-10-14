/**
 * @file test_ast_compare.cpp
 * @brief Unit tests for AST comparison utilities
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 */

#include "vj/token.hpp"
#include "vj/ast_compare.hpp"
using enum ASTCompareFlags;
#include "vj/ast_clone.hpp"
using enum ASTCloneFlags;
#include "vj/arena.hpp"
#include "vj/module.hpp"
extern "C" {
#include "llstar_test_helpers.h"
}

#include <cstdio>
#include <cstring>

using enum Visibility;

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

    LLStarParser* parser = llstar_parser_create(source, arena);

    return reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));
}

// ============================================================================
// Result Constructor Tests
// ============================================================================

TEST(result_equal) {
    ASTCompareResult const result = ast_compare_result_equal();
    ASSERT_TRUE(result.equal);
    ASSERT_EQ(result.reason, nullptr);
    ASSERT_EQ(result.node_a, nullptr);
    ASSERT_EQ(result.node_b, nullptr);
    ASSERT_EQ(result.depth, 0);
    return true;
}

TEST(result_diff) {
    int a = 1;
    int b = 2;
    ASTCompareResult const result = ast_compare_result_diff("test reason", &a, &b, 5);
    ASSERT_FALSE(result.equal);
    ASSERT_NE(result.reason, nullptr);
    ASSERT_EQ(result.node_a, &a);
    ASSERT_EQ(result.node_b, &b);
    ASSERT_EQ(result.depth, 5);
    return true;
}

// ============================================================================
// Location Comparison Tests
// ============================================================================

TEST(location_equal) {
    Location const a = {1, 5, 10};
    Location const b = {1, 5, 10};
    Location const c = {2, 5, 10};

    ASSERT_TRUE(ast_location_equal(a, b));
    ASSERT_FALSE(ast_location_equal(a, c));
    return true;
}

// ============================================================================
// Expression Comparison Tests
// ============================================================================

TEST(expr_null_equal) {
    ASSERT_TRUE(ast_expr_equal(nullptr, nullptr, AST_CMP_DEFAULT));
    return true;
}

TEST(expr_null_diff) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};
    ASTExpr const* expr = ast_integer_lit(&arena, 42, loc);

    ASSERT_FALSE(ast_expr_equal(expr, nullptr, AST_CMP_DEFAULT));
    ASSERT_FALSE(ast_expr_equal(nullptr, expr, AST_CMP_DEFAULT));

    arena_destroy_contents(&arena);
    return true;
}

TEST(expr_integer_equal) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};
    ASTExpr const* a = ast_integer_lit(&arena, 42, loc);
    ASTExpr const* b = ast_integer_lit(&arena, 42, loc);

    ASSERT_TRUE(ast_expr_equal(a, b, AST_CMP_DEFAULT));

    arena_destroy_contents(&arena);
    return true;
}

TEST(expr_integer_diff_value) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};
    ASTExpr const* a = ast_integer_lit(&arena, 42, loc);
    ASTExpr const* b = ast_integer_lit(&arena, 99, loc);

    ASSERT_FALSE(ast_expr_equal(a, b, AST_CMP_DEFAULT));

    ASTCompareResult const result = ast_expr_compare(a, b, AST_CMP_DEFAULT);
    ASSERT_FALSE(result.equal);
    ASSERT_NE(result.reason, nullptr);

    arena_destroy_contents(&arena);
    return true;
}

TEST(expr_integer_diff_location) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc1 = {1, 1, 0};
    Location const loc2 = {2, 5, 10};
    ASTExpr const* a = ast_integer_lit(&arena, 42, loc1);
    ASTExpr const* b = ast_integer_lit(&arena, 42, loc2);

    // With location comparison
    ASSERT_FALSE(ast_expr_equal(a, b, AST_CMP_DEFAULT));

    // Ignoring location
    ASSERT_TRUE(ast_expr_equal(a, b, AST_CMP_IGNORE_LOCATION));

    arena_destroy_contents(&arena);
    return true;
}

TEST(expr_float_equal) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};
    ASTExpr const* a = ast_float_lit(&arena, 3.14, loc);
    ASTExpr const* b = ast_float_lit(&arena, 3.14, loc);

    ASSERT_TRUE(ast_expr_equal(a, b, AST_CMP_DEFAULT));

    arena_destroy_contents(&arena);
    return true;
}

TEST(expr_string_equal) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};
    ASTExpr const* a = ast_string_lit(&arena, "hello", 5, loc);
    ASTExpr const* b = ast_string_lit(&arena, "hello", 5, loc);

    ASSERT_TRUE(ast_expr_equal(a, b, AST_CMP_DEFAULT));

    arena_destroy_contents(&arena);
    return true;
}

TEST(expr_string_diff) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};
    ASTExpr const* a = ast_string_lit(&arena, "hello", 5, loc);
    ASTExpr const* b = ast_string_lit(&arena, "world", 5, loc);

    ASSERT_FALSE(ast_expr_equal(a, b, AST_CMP_DEFAULT));

    arena_destroy_contents(&arena);
    return true;
}

TEST(expr_bool_equal) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};
    ASTExpr const* a = ast_bool_lit(&arena, true, loc);
    ASTExpr const* b = ast_bool_lit(&arena, true, loc);

    ASSERT_TRUE(ast_expr_equal(a, b, AST_CMP_DEFAULT));

    arena_destroy_contents(&arena);
    return true;
}

TEST(expr_identifier_equal) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};
    ASTExpr const* a = ast_identifier(&arena, "foo", 3, loc);
    ASTExpr const* b = ast_identifier(&arena, "foo", 3, loc);

    ASSERT_TRUE(ast_expr_equal(a, b, AST_CMP_DEFAULT));

    arena_destroy_contents(&arena);
    return true;
}

TEST(expr_identifier_diff) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};
    ASTExpr const* a = ast_identifier(&arena, "foo", 3, loc);
    ASTExpr const* b = ast_identifier(&arena, "bar", 3, loc);

    ASSERT_FALSE(ast_expr_equal(a, b, AST_CMP_DEFAULT));

    arena_destroy_contents(&arena);
    return true;
}

TEST(expr_binary_equal) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};
    ASTExpr* left1 = ast_integer_lit(&arena, 1, loc);
    ASTExpr* right1 = ast_integer_lit(&arena, 2, loc);
    ASTExpr const* a = ast_binary_expr(&arena, left1, TOKEN_PLUS, right1, loc);

    ASTExpr* left2 = ast_integer_lit(&arena, 1, loc);
    ASTExpr* right2 = ast_integer_lit(&arena, 2, loc);
    ASTExpr const* b = ast_binary_expr(&arena, left2, TOKEN_PLUS, right2, loc);

    ASSERT_TRUE(ast_expr_equal(a, b, AST_CMP_DEFAULT));

    arena_destroy_contents(&arena);
    return true;
}

TEST(expr_binary_diff_op) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};
    ASTExpr* left1 = ast_integer_lit(&arena, 1, loc);
    ASTExpr* right1 = ast_integer_lit(&arena, 2, loc);
    ASTExpr const* a = ast_binary_expr(&arena, left1, TOKEN_PLUS, right1, loc);

    ASTExpr* left2 = ast_integer_lit(&arena, 1, loc);
    ASTExpr* right2 = ast_integer_lit(&arena, 2, loc);
    ASTExpr const* b = ast_binary_expr(&arena, left2, TOKEN_MINUS, right2, loc);

    ASSERT_FALSE(ast_expr_equal(a, b, AST_CMP_DEFAULT));

    arena_destroy_contents(&arena);
    return true;
}

TEST(expr_unary_equal) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};
    ASTExpr* operand1 = ast_integer_lit(&arena, 5, loc);
    ASTExpr const* a = ast_unary_expr(&arena, TOKEN_MINUS, operand1, true, loc);

    ASTExpr* operand2 = ast_integer_lit(&arena, 5, loc);
    ASTExpr const* b = ast_unary_expr(&arena, TOKEN_MINUS, operand2, true, loc);

    ASSERT_TRUE(ast_expr_equal(a, b, AST_CMP_DEFAULT));

    arena_destroy_contents(&arena);
    return true;
}

TEST(expr_grouping_equal) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};
    ASTExpr* inner1 = ast_integer_lit(&arena, 42, loc);
    ASTExpr const* a = ast_grouping_expr(&arena, inner1, loc);

    ASTExpr* inner2 = ast_integer_lit(&arena, 42, loc);
    ASTExpr const* b = ast_grouping_expr(&arena, inner2, loc);

    ASSERT_TRUE(ast_expr_equal(a, b, AST_CMP_DEFAULT));

    arena_destroy_contents(&arena);
    return true;
}

TEST(expr_ignore_parens) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};
    ASTExpr* inner = ast_integer_lit(&arena, 42, loc);
    ASTExpr const* grouped = ast_grouping_expr(&arena, inner, loc);
    ASTExpr const* plain = ast_integer_lit(&arena, 42, loc);

    // With default flags, they're different
    ASSERT_FALSE(ast_expr_equal(grouped, plain, AST_CMP_IGNORE_LOCATION));

    // With IGNORE_PARENS, they're equal
    ASSERT_TRUE(ast_expr_equal(grouped, plain, AST_CMP_IGNORE_LOCATION_AND_PARENS));

    arena_destroy_contents(&arena);
    return true;
}

TEST(expr_type_mismatch) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};
    ASTExpr const* a = ast_integer_lit(&arena, 42, loc);
    ASTExpr const* b = ast_float_lit(&arena, 42.0, loc);

    ASSERT_FALSE(ast_expr_equal(a, b, AST_CMP_DEFAULT));

    ASTCompareResult const result = ast_expr_compare(a, b, AST_CMP_DEFAULT);
    ASSERT_FALSE(result.equal);
    ASSERT_NE(result.reason, nullptr);

    arena_destroy_contents(&arena);
    return true;
}

TEST(expr_extended_families_detect_leaf_mutation) {
    Arena source;
    Arena cloned;
    arena_init(&source, 16384);
    arena_init(&cloned, 16384);
    Location const loc = {1, 1, 0};

    ASTInterpPart* parts = static_cast<ASTInterpPart*>(
        arena_alloc(&source, sizeof(ASTInterpPart)));
    memset(parts, 0, sizeof(ASTInterpPart));
    parts[0].as.expr = ast_scope_expr(
        &source, ast_identifier(&source, "Module", 6, loc), "value", 5, loc);
    ASTStructField* fields = static_cast<ASTStructField*>(
        arena_alloc(&source, sizeof(ASTStructField)));
    fields[0] = ASTStructField{
        "text", 4, ast_interpolated_str(&source, parts, 1, loc), false, false};
    ASTExpr** args = static_cast<ASTExpr**>(arena_alloc(&source, sizeof(ASTExpr*)));
    args[0] = ast_comptime_expr(
        &source, ast_struct_lit(&source, "Message", 7, fields, 1, loc), nullptr, false, loc);
    ASTExpr const* original = ast_macro_call_expr(&source, "emit", 4, args, 1, loc);
    ASTExpr const* copy = ast_clone_expr(&cloned, original, AST_CLONE_DEFAULT);

    ASSERT_TRUE(ast_expr_equal(original, copy, AST_CMP_DEFAULT));
    ASTExpr* copied_scope = copy->as.macro_call.args[0]
                                ->as.comptime.expr->as.struct_lit.fields[0]
                                .value->as.interpolated.parts[0].as.expr;
    copied_scope->as.scope.name = "other";
    copied_scope->as.scope.name_length = 5;
    ASSERT_FALSE(ast_expr_equal(original, copy, AST_CMP_DEFAULT));

    arena_destroy_contents(&source);
    arena_destroy_contents(&cloned);
    return true;
}

// ============================================================================
// Statement Comparison Tests
// ============================================================================

TEST(stmt_null_equal) {
    ASSERT_TRUE(ast_stmt_equal(nullptr, nullptr, AST_CMP_DEFAULT));
    return true;
}

TEST(stmt_expression_equal) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};
    ASTExpr* expr1 = ast_integer_lit(&arena, 42, loc);
    ASTStmt const* a = ast_expr_stmt(&arena, expr1, loc);

    ASTExpr* expr2 = ast_integer_lit(&arena, 42, loc);
    ASTStmt const* b = ast_expr_stmt(&arena, expr2, loc);

    ASSERT_TRUE(ast_stmt_equal(a, b, AST_CMP_DEFAULT));

    arena_destroy_contents(&arena);
    return true;
}

TEST(stmt_block_equal) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};

    ASTExpr* expr1 = ast_integer_lit(&arena, 1, loc);
    ASTStmt* stmt1 = ast_expr_stmt(&arena, expr1, loc);
    ASTStmt** stmts1 = static_cast<ASTStmt**>(arena_alloc(&arena, sizeof(ASTStmt*)));
    stmts1[0] = stmt1;
    ASTStmt const* a = ast_block_stmt(&arena, stmts1, 1, loc);

    ASTExpr* expr2 = ast_integer_lit(&arena, 1, loc);
    ASTStmt* stmt2 = ast_expr_stmt(&arena, expr2, loc);
    ASTStmt** stmts2 = static_cast<ASTStmt**>(arena_alloc(&arena, sizeof(ASTStmt*)));
    stmts2[0] = stmt2;
    ASTStmt const* b = ast_block_stmt(&arena, stmts2, 1, loc);

    ASSERT_TRUE(ast_stmt_equal(a, b, AST_CMP_DEFAULT));

    arena_destroy_contents(&arena);
    return true;
}

TEST(stmt_workflow_block_metadata) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};
    ASTStmt* join_body_a = ast_block_stmt(&arena, nullptr, 0, loc);
    ASTStmt* join_body_b = ast_block_stmt(&arena, nullptr, 0, loc);
    ASTStmt* join_a = ast_workflow_join_stmt(&arena, ASTWorkflowJoinMode::AST_WORKFLOW_JOIN_ALL, join_body_a, loc);
    ASTStmt* join_b = ast_workflow_join_stmt(&arena, ASTWorkflowJoinMode::AST_WORKFLOW_JOIN_ALL, join_body_b, loc);
    ASSERT_TRUE(ast_stmt_equal(join_a, join_b, AST_CMP_DEFAULT));
    join_b->as.block.workflow_join_mode = ASTWorkflowJoinMode::AST_WORKFLOW_JOIN_NONE;
    ASSERT_FALSE(ast_stmt_equal(join_a, join_b, AST_CMP_DEFAULT));

    ASTStmt* retry_body_a = ast_block_stmt(&arena, nullptr, 0, loc);
    ASTStmt* retry_body_b = ast_block_stmt(&arena, nullptr, 0, loc);
    ASTStmt* retry_a = ast_workflow_retry_stmt(&arena, 3, retry_body_a, loc);
    ASTStmt* retry_b = ast_workflow_retry_stmt(&arena, 3, retry_body_b, loc);
    ASSERT_TRUE(ast_stmt_equal(retry_a, retry_b, AST_CMP_DEFAULT));
    retry_b->as.block.workflow_retry_max_attempts = 4;
    ASSERT_FALSE(ast_stmt_equal(retry_a, retry_b, AST_CMP_DEFAULT));

    ASTStmt* timeout_body_a = ast_block_stmt(&arena, nullptr, 0, loc);
    ASTStmt* timeout_handler_a = ast_block_stmt(&arena, nullptr, 0, loc);
    ASTStmt* timeout_body_b = ast_block_stmt(&arena, nullptr, 0, loc);
    ASTStmt* timeout_handler_b = ast_block_stmt(&arena, nullptr, 0, loc);
    ASTStmt* timeout_a = ast_workflow_timeout_stmt(
        &arena, 5000, timeout_body_a, timeout_handler_a, loc);
    ASTStmt* timeout_b = ast_workflow_timeout_stmt(
        &arena, 5000, timeout_body_b, timeout_handler_b, loc);
    ASSERT_TRUE(ast_stmt_equal(timeout_a, timeout_b, AST_CMP_DEFAULT));
    timeout_b->as.block.workflow_timeout_ms = 6000;
    ASSERT_FALSE(ast_stmt_equal(timeout_a, timeout_b, AST_CMP_DEFAULT));
    timeout_b->as.block.workflow_timeout_ms = 5000;
    timeout_handler_b->as.block.workflow_retry_max_attempts = 1;
    ASSERT_FALSE(ast_stmt_equal(timeout_a, timeout_b, AST_CMP_DEFAULT));

    ASTWorkflowChoiceArm choice_arms_a[] = {
        {ast_bool_lit(&arena, true, loc), ast_block_stmt(&arena, nullptr, 0, loc), false},
        {nullptr, ast_block_stmt(&arena, nullptr, 0, loc), true},
    };
    ASTWorkflowChoiceArm choice_arms_b[] = {
        {ast_bool_lit(&arena, true, loc), ast_block_stmt(&arena, nullptr, 0, loc), false},
        {nullptr, ast_block_stmt(&arena, nullptr, 0, loc), true},
    };
    ASTStmt* choose_a = ast_workflow_choose_stmt(&arena, choice_arms_a, 2, loc);
    ASTStmt* choose_b = ast_workflow_choose_stmt(&arena, choice_arms_b, 2, loc);
    ASSERT_TRUE(ast_stmt_equal(choose_a, choose_b, AST_CMP_DEFAULT));
    choice_arms_b[0].is_else = true;
    ASSERT_FALSE(ast_stmt_equal(choose_a, choose_b, AST_CMP_DEFAULT));

    arena_destroy_contents(&arena);
    return true;
}

TEST(stmt_if_equal) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};

    ASTExpr* cond1 = ast_bool_lit(&arena, true, loc);
    ASTExpr* body_expr1 = ast_integer_lit(&arena, 1, loc);
    ASTStmt* body1 = ast_expr_stmt(&arena, body_expr1, loc);
    ASTStmt const* a = ast_if_stmt(&arena, cond1, body1, nullptr, loc);

    ASTExpr* cond2 = ast_bool_lit(&arena, true, loc);
    ASTExpr* body_expr2 = ast_integer_lit(&arena, 1, loc);
    ASTStmt* body2 = ast_expr_stmt(&arena, body_expr2, loc);
    ASTStmt const* b = ast_if_stmt(&arena, cond2, body2, nullptr, loc);

    ASSERT_TRUE(ast_stmt_equal(a, b, AST_CMP_DEFAULT));

    arena_destroy_contents(&arena);
    return true;
}

TEST(stmt_return_equal) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};

    ASTExpr* val1 = ast_integer_lit(&arena, 42, loc);
    ASTStmt const* a = ast_return_stmt(&arena, val1, loc);

    ASTExpr* val2 = ast_integer_lit(&arena, 42, loc);
    ASTStmt const* b = ast_return_stmt(&arena, val2, loc);

    ASSERT_TRUE(ast_stmt_equal(a, b, AST_CMP_DEFAULT));

    arena_destroy_contents(&arena);
    return true;
}

TEST(stmt_control_equal) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};

    ASTStmt const* break_a = ast_break_stmt(&arena, loc);
    ASTStmt const* break_b = ast_break_stmt(&arena, loc);
    ASSERT_TRUE(ast_stmt_equal(break_a, break_b, AST_CMP_DEFAULT));

    ASTStmt const* cont_a = ast_continue_stmt(&arena, loc);
    ASTStmt const* cont_b = ast_continue_stmt(&arena, loc);
    ASSERT_TRUE(ast_stmt_equal(cont_a, cont_b, AST_CMP_DEFAULT));

    arena_destroy_contents(&arena);
    return true;
}

TEST(stmt_extended_families_detect_leaf_mutation) {
    Arena source;
    Arena cloned;
    arena_init(&source, 8192);
    arena_init(&cloned, 8192);
    Location const loc = {1, 1, 0};
    ASTStmt const* original = ast_for_in_stmt(
        &source, "item", 4, ast_integer_lit(&source, 1, loc), ast_integer_lit(&source, 5, loc),
        true, ast_comptime_stmt(&source, ast_empty_stmt(&source, loc), loc), loc);
    ASTStmt* copy = ast_clone_stmt(&cloned, original, AST_CLONE_DEFAULT);
    ASSERT_TRUE(ast_stmt_equal(original, copy, AST_CMP_DEFAULT));
    copy->as.for_in.range_inclusive = false;
    ASSERT_FALSE(ast_stmt_equal(original, copy, AST_CMP_DEFAULT));
    arena_destroy_contents(&source);
    arena_destroy_contents(&cloned);
    return true;
}

// ============================================================================
// Declaration Comparison Tests
// ============================================================================

TEST(decl_null_equal) {
    ASSERT_TRUE(ast_decl_equal(nullptr, nullptr, AST_CMP_DEFAULT));
    return true;
}

TEST(decl_var_equal) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};

    ASTExpr* init1 = ast_integer_lit(&arena, 42, loc);
    ASTDecl const* a = ast_var_decl(&arena, "x", 1, init1, false, loc);

    ASTExpr* init2 = ast_integer_lit(&arena, 42, loc);
    ASTDecl const* b = ast_var_decl(&arena, "x", 1, init2, false, loc);

    ASSERT_TRUE(ast_decl_equal(a, b, AST_CMP_DEFAULT));

    arena_destroy_contents(&arena);
    return true;
}

TEST(decl_var_diff_name) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};

    ASTExpr* init1 = ast_integer_lit(&arena, 42, loc);
    ASTDecl const* a = ast_var_decl(&arena, "x", 1, init1, false, loc);

    ASTExpr* init2 = ast_integer_lit(&arena, 42, loc);
    ASTDecl const* b = ast_var_decl(&arena, "y", 1, init2, false, loc);

    ASSERT_FALSE(ast_decl_equal(a, b, AST_CMP_DEFAULT));

    arena_destroy_contents(&arena);
    return true;
}

TEST(decl_var_diff_mutability) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};

    ASTExpr* init1 = ast_integer_lit(&arena, 42, loc);
    ASTDecl const* a = ast_var_decl(&arena, "x", 1, init1, false, loc);

    ASTExpr* init2 = ast_integer_lit(&arena, 42, loc);
    ASTDecl const* b = ast_var_decl(&arena, "x", 1, init2, true, loc);

    ASSERT_FALSE(ast_decl_equal(a, b, AST_CMP_DEFAULT));

    arena_destroy_contents(&arena);
    return true;
}

TEST(decl_extended_families_detect_leaf_mutation) {
    Arena source;
    Arena cloned;
    arena_init(&source, 32768);
    arena_init(&cloned, 32768);
    Location const loc = {1, 1, 0};

    ASTStructFieldDecl* fields = static_cast<ASTStructFieldDecl*>(
        arena_alloc(&source, sizeof(ASTStructFieldDecl)));
    memset(fields, 0, sizeof(ASTStructFieldDecl));
    fields[0].name = "value";
    fields[0].name_length = 5;
    fields[0].type_expr = ast_type_named(&source, "int", 3, loc);
    ASTDecl* structure = ast_struct_decl(
        &source, "Box", 3, nullptr, 0, fields, 1, nullptr, 0, nullptr, 0, loc);

    ASTEnumVariant* variants = static_cast<ASTEnumVariant*>(
        arena_alloc(&source, sizeof(ASTEnumVariant)));
    memset(variants, 0, sizeof(ASTEnumVariant));
    variants[0].name = "None";
    variants[0].name_length = 4;
    ASTDecl* enumeration = ast_enum_decl(
        &source, "Option", 6, nullptr, 0, variants, 1, loc);
    ASTDecl* macro = ast_macro_decl(
        &source, "identity", 8, nullptr, 0, ast_empty_stmt(&source, loc), loc);
    ASTDecl* alias = ast_type_alias_decl(
        &source, "Value", 5, nullptr, 0, ast_type_named(&source, "int", 3, loc), loc);
    ASTDecl** children = static_cast<ASTDecl**>(
        arena_alloc(&source, 4 * sizeof(ASTDecl*)));
    children[0] = structure;
    children[1] = enumeration;
    children[2] = macro;
    children[3] = alias;
    ASTDecl* original = ast_module_decl(&source, "model", 5, children, 4, loc);
    original->visibility.level = VISIBILITY_PUBLIC;
    ASTDecl* copy = ast_clone_decl(&cloned, original, AST_CLONE_DEFAULT);

    ASSERT_TRUE(ast_decl_equal(original, copy, AST_CMP_DEFAULT));
    copy->visibility.level = VISIBILITY_PRIVATE;
    ASSERT_FALSE(ast_decl_equal(original, copy, AST_CMP_DEFAULT));
    copy->visibility.level = VISIBILITY_PUBLIC;
    copy->as.module.declarations[0]->as.struct_decl.fields[0].name = "other";
    copy->as.module.declarations[0]->as.struct_decl.fields[0].name_length = 5;
    ASSERT_FALSE(ast_decl_equal(original, copy, AST_CMP_DEFAULT));
    copy->as.module.declarations[0]->as.struct_decl.fields[0].name = "value";
    copy->as.module.declarations[1]->as.enum_decl.variants[0].name = "Some";
    ASSERT_FALSE(ast_decl_equal(original, copy, AST_CMP_DEFAULT));
    copy->as.module.declarations[1]->as.enum_decl.variants[0].name = "None";
    copy->as.module.declarations[2]->as.macro.name = "changed";
    copy->as.module.declarations[2]->as.macro.name_length = 7;
    ASSERT_FALSE(ast_decl_equal(original, copy, AST_CMP_DEFAULT));
    copy->as.module.declarations[2]->as.macro.name = "identity";
    copy->as.module.declarations[2]->as.macro.name_length = 8;
    copy->as.module.declarations[3]->as.type_alias.aliased_type->as.named.name = "string";
    copy->as.module.declarations[3]->as.type_alias.aliased_type->as.named.length = 6;
    ASSERT_FALSE(ast_decl_equal(original, copy, AST_CMP_DEFAULT));
    copy->as.module.declarations[3]->as.type_alias.aliased_type->as.named.name = "int";
    copy->as.module.declarations[3]->as.type_alias.aliased_type->as.named.length = 3;
    arena_destroy_contents(&source);
    arena_destroy_contents(&cloned);
    return true;
}

// ============================================================================
// Program Comparison Tests
// ============================================================================

TEST(program_null_equal) {
    ASSERT_TRUE(ast_program_equal(nullptr, nullptr, AST_CMP_DEFAULT));
    return true;
}

TEST(program_parsed_equal) {
    Arena arena1;
    Arena arena2;
    arena_init(&arena1, 4096);
    arena_init(&arena2, 4096);

    const char* source = "let x = 42";

    ASTProgram const* a = parse_source(source, &arena1);
    ASTProgram const* b = parse_source(source, &arena2);

    ASSERT_NE(a, nullptr);
    ASSERT_NE(b, nullptr);

    // Different locations but same structure
    ASSERT_TRUE(ast_program_equal(a, b, AST_CMP_IGNORE_LOCATION));

    arena_destroy_contents(&arena1);
    arena_destroy_contents(&arena2);
    return true;
}

TEST(program_parsed_diff) {
    Arena arena1;
    Arena arena2;
    arena_init(&arena1, 4096);
    arena_init(&arena2, 4096);

    ASTProgram const* a = parse_source("let x = 42", &arena1);
    ASTProgram const* b = parse_source("let x = 99", &arena2);

    ASSERT_NE(a, nullptr);
    ASSERT_NE(b, nullptr);

    ASSERT_FALSE(ast_program_equal(a, b, AST_CMP_IGNORE_LOCATION));

    ASTCompareResult const result = ast_program_compare(a, b, AST_CMP_IGNORE_LOCATION);
    ASSERT_FALSE(result.equal);
    ASSERT_NE(result.reason, nullptr);

    arena_destroy_contents(&arena1);
    arena_destroy_contents(&arena2);
    return true;
}

TEST(program_complex_equal) {
    Arena arena1;
    Arena arena2;
    arena_init(&arena1, 8192);
    arena_init(&arena2, 8192);

    const char* source =
        "let x = 1\n"
        "let y = 2\n"
        "x + y";

    ASTProgram const* a = parse_source(source, &arena1);
    ASTProgram const* b = parse_source(source, &arena2);

    ASSERT_NE(a, nullptr);
    ASSERT_NE(b, nullptr);
    ASSERT_TRUE(ast_program_equal(a, b, AST_CMP_IGNORE_LOCATION));

    arena_destroy_contents(&arena1);
    arena_destroy_contents(&arena2);
    return true;
}

// ============================================================================
// Parameter Comparison Tests
// ============================================================================

TEST(params_equal) {
    ASTParam a[] = {
        {.name = "x", .name_length = 1, .type_name = "int", .type_name_length = 3, .type_expr = nullptr, .is_variadic = false, .default_expr = nullptr},
        {.name = "y", .name_length = 1, .type_name = "int", .type_name_length = 3, .type_expr = nullptr, .is_variadic = false, .default_expr = nullptr}
    };
    ASTParam b[] = {
        {.name = "x", .name_length = 1, .type_name = "int", .type_name_length = 3, .type_expr = nullptr, .is_variadic = false, .default_expr = nullptr},
        {.name = "y", .name_length = 1, .type_name = "int", .type_name_length = 3, .type_expr = nullptr, .is_variadic = false, .default_expr = nullptr}
    };

    ASSERT_TRUE(ast_params_equal(a, 2, b, 2, AST_CMP_DEFAULT));
    return true;
}

TEST(params_diff_count) {
    ASTParam a[] = {
        {.name = "x", .name_length = 1, .type_name = "int", .type_name_length = 3, .type_expr = nullptr, .is_variadic = false, .default_expr = nullptr}
    };
    ASTParam b[] = {
        {.name = "x", .name_length = 1, .type_name = "int", .type_name_length = 3, .type_expr = nullptr, .is_variadic = false, .default_expr = nullptr},
        {.name = "y", .name_length = 1, .type_name = "int", .type_name_length = 3, .type_expr = nullptr, .is_variadic = false, .default_expr = nullptr}
    };

    ASSERT_FALSE(ast_params_equal(a, 1, b, 2, AST_CMP_DEFAULT));
    return true;
}

TEST(params_diff_name) {
    ASTParam a[] = {{.name = "x", .name_length = 1, .type_name = "int", .type_name_length = 3, .type_expr = nullptr, .is_variadic = false, .default_expr = nullptr}};
    ASTParam b[] = {{.name = "y", .name_length = 1, .type_name = "int", .type_name_length = 3, .type_expr = nullptr, .is_variadic = false, .default_expr = nullptr}};

    ASSERT_FALSE(ast_params_equal(a, 1, b, 1, AST_CMP_DEFAULT));
    return true;
}

TEST(params_ignore_types) {
    ASTParam a[] = {{.name = "x", .name_length = 1, .type_name = "int", .type_name_length = 3, .type_expr = nullptr, .is_variadic = false, .default_expr = nullptr}};
    ASTParam b[] = {{.name = "x", .name_length = 1, .type_name = "float", .type_name_length = 5,
                     .type_expr = nullptr, .is_variadic = false, .default_expr = nullptr}};

    ASSERT_FALSE(ast_params_equal(a, 1, b, 1, AST_CMP_DEFAULT));
    ASSERT_TRUE(ast_params_equal(a, 1, b, 1, AST_CMP_IGNORE_TYPES));
    return true;
}

// ============================================================================
// Detailed Result Tests
// ============================================================================

TEST(compare_result_depth) {
    Arena arena;
    arena_init(&arena, 4096);

    Location const loc = {1, 1, 0};

    // Create nested binary expression: (1 + 2) + 3
    ASTExpr* one_a = ast_integer_lit(&arena, 1, loc);
    ASTExpr* two_a = ast_integer_lit(&arena, 2, loc);
    ASTExpr* inner_a = ast_binary_expr(&arena, one_a, TOKEN_PLUS, two_a, loc);
    ASTExpr* three_a = ast_integer_lit(&arena, 3, loc);
    ASTExpr const* outer_a = ast_binary_expr(&arena, inner_a, TOKEN_PLUS, three_a, loc);

    // Create (1 + 99) + 3 - difference is at depth 2
    ASTExpr* one_b = ast_integer_lit(&arena, 1, loc);
    ASTExpr* ninetynine = ast_integer_lit(&arena, 99, loc);  // Different!
    ASTExpr* inner_b = ast_binary_expr(&arena, one_b, TOKEN_PLUS, ninetynine, loc);
    ASTExpr* three_b = ast_integer_lit(&arena, 3, loc);
    ASTExpr const* outer_b = ast_binary_expr(&arena, inner_b, TOKEN_PLUS, three_b, loc);

    ASTCompareResult const result = ast_expr_compare(outer_a, outer_b, AST_CMP_DEFAULT);
    ASSERT_FALSE(result.equal);
    ASSERT(result.depth >= 2);  // Should find difference in nested child

    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Main
// ============================================================================

static void run_ast_compare_expression_core_tests(void) {
    printf("Expression Comparison Tests:\n");
    RUN_TEST(expr_null_equal); RUN_TEST(expr_null_diff); RUN_TEST(expr_integer_equal);
    RUN_TEST(expr_integer_diff_value); RUN_TEST(expr_integer_diff_location); RUN_TEST(expr_float_equal);
    RUN_TEST(expr_string_equal); RUN_TEST(expr_string_diff); RUN_TEST(expr_bool_equal);
}

static void run_ast_compare_expression_operator_tests(void) {
    RUN_TEST(expr_identifier_equal); RUN_TEST(expr_identifier_diff); RUN_TEST(expr_binary_equal);
    RUN_TEST(expr_binary_diff_op); RUN_TEST(expr_unary_equal); RUN_TEST(expr_grouping_equal);
    RUN_TEST(expr_ignore_parens); RUN_TEST(expr_type_mismatch);
    RUN_TEST(expr_extended_families_detect_leaf_mutation);
}

static void run_ast_compare_statement_tests(void) {
    printf("\nStatement Comparison Tests:\n");
    RUN_TEST(stmt_null_equal); RUN_TEST(stmt_expression_equal); RUN_TEST(stmt_block_equal);
    RUN_TEST(stmt_workflow_block_metadata);
    RUN_TEST(stmt_if_equal); RUN_TEST(stmt_return_equal); RUN_TEST(stmt_control_equal);
    RUN_TEST(stmt_extended_families_detect_leaf_mutation);
}

static void run_ast_compare_declaration_tests(void) {
    printf("\nDeclaration Comparison Tests:\n");
    RUN_TEST(decl_null_equal); RUN_TEST(decl_var_equal); RUN_TEST(decl_var_diff_name);
    RUN_TEST(decl_var_diff_mutability); RUN_TEST(decl_extended_families_detect_leaf_mutation);
}

static void run_ast_compare_program_tests(void) {
    printf("\nProgram Comparison Tests:\n");
    RUN_TEST(program_null_equal); RUN_TEST(program_parsed_equal);
    RUN_TEST(program_parsed_diff); RUN_TEST(program_complex_equal);
    printf("\nParameter Comparison Tests:\n");
    RUN_TEST(params_equal); RUN_TEST(params_diff_count); RUN_TEST(params_diff_name);
    RUN_TEST(params_ignore_types);
    printf("\nDetailed Result Tests:\n");
    RUN_TEST(compare_result_depth);
}

int main(void) {
    printf("\n=== AST Compare Tests ===\n\n");

    printf("Result Constructor Tests:\n");
    RUN_TEST(result_equal); RUN_TEST(result_diff);
    printf("\nLocation Comparison Tests:\n");
    RUN_TEST(location_equal);
    run_ast_compare_expression_core_tests();
    run_ast_compare_expression_operator_tests();
    run_ast_compare_statement_tests();
    run_ast_compare_declaration_tests();
    run_ast_compare_program_tests();

    printf("\n=== Results: %d/%d tests passed ===\n\n",
           tests_passed, tests_passed + tests_failed);

    return tests_failed > 0 ? 1 : 0;
}
#include "vj/ast.hpp"

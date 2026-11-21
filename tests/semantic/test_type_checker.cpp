/**
 * @file test_type_checker.cpp
 * @brief Unit tests for the type checker
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 */

#include "vj/token.hpp"
#include "vj/scope.hpp"
#include "vj/symbol_table.hpp"
#include "vj/type_checker.hpp"
#include "vj/arena.hpp"
#include "vj/type.hpp"
using enum TypeKind;
extern "C" {
#include "vj/llstar_parser.hpp"
}

#include "../parser/llstar_test_helpers.h"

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

static Location make_loc(size_t line, size_t col, size_t offset) {
    Location loc = {line, col, offset};
    return loc;
}

static bool check_private_builtin_access(const char* source_path, bool should_succeed) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    SymbolTable* symbols = symbol_table_create();
    if (!symbols) return false;

    SourceLocation const loc = source_location_create("<builtin>", 0, 0, 0);
    Symbol* builtin = symbol_table_define(symbols, "_array_len", SYMBOL_FUNCTION,
                                          SYMBOL_FLAG_BUILTIN | SYMBOL_FLAG_EXPORTED, loc);
    if (!builtin) {
        symbol_table_destroy(symbols);
        return false;
    }
    builtin->module_path = "std.array";
    Type* params[] = {type_any(&types)};
    symbol_set_type(builtin, type_function(&types, params, 1, type_int(&types), false));
    symbol_mark_initialized(builtin);

    TypeChecker checker;
    if (!type_checker_init(&checker, &types, symbols, &arena)) {
        symbol_table_destroy(symbols);
        return false;
    }
    type_checker_set_source_path(&checker, source_path);
    ASTExpr const* identifier = ast_identifier(&arena, "_array_len", 10, make_loc(1, 1, 0));
    Type const* result = type_check_identifier(&checker, identifier);
    bool const succeeded =
        (result != nullptr) && result->kind == TYPE_FUNCTION && !type_checker_has_errors(&checker);

    if (succeeded != should_succeed) {
        printf("\n    private builtin path=%s result=%d errors=%zu expected_success=%d",
               source_path, result ? (int)result->kind : -1, checker.error_count,
               should_succeed ? 1 : 0);
    }

    type_checker_destroy(&checker);
    symbol_table_destroy(symbols);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return succeeded == should_succeed;
}

// ============================================================================
// Initialization Tests
// ============================================================================

TEST(checker_init) {
    Arena arena;
    arena_init(&arena, 4096);

    TypeContext types;
    type_context_init(&types, &arena);

    TypeChecker checker;
    ASSERT_TRUE(type_checker_init(&checker, &types, nullptr, &arena));
    ASSERT_EQ(checker.error_count, 0);
    ASSERT_EQ(checker.expressions_checked, 0);

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(checker_init_null) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);

    TypeChecker checker;
    ASSERT_FALSE(type_checker_init(nullptr, &types, nullptr, &arena));
    ASSERT_FALSE(type_checker_init(&checker, nullptr, nullptr, &arena));
    ASSERT_FALSE(type_checker_init(&checker, &types, nullptr, nullptr));

    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(checker_reset) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    // Add some stats
    checker.expressions_checked = 10;
    checker.literals_checked = 5;

    type_checker_reset(&checker);

    ASSERT_EQ(checker.expressions_checked, 0);
    ASSERT_EQ(checker.literals_checked, 0);
    ASSERT_EQ(checker.error_count, 0);

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(private_builtin_rejected_from_project_source) {
    return check_private_builtin_access("/workspace/app/main.vj", false);
}

TEST(private_builtin_rejects_stdlib_directory_spoofing) {
    return check_private_builtin_access("/tmp/stdlib/array.vj", false);
}

TEST(private_builtin_accepts_owning_module) {
    return check_private_builtin_access("/workspace/stdlib/std/array.vj", true);
}

TEST(private_builtin_rejects_different_stdlib_owner) {
    return check_private_builtin_access("/workspace/stdlib/std/json.vj", false);
}

// ============================================================================
// Literal Type Checking Tests
// ============================================================================

TEST(check_integer_literal) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTExpr const* expr = ast_integer_lit(&arena, 42, make_loc(1, 1, 0));
    Type const* result = type_check_integer(&checker, expr);

    ASSERT_EQ(result->kind, TYPE_INT);
    ASSERT_EQ(checker.literals_checked, 1);

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(check_float_literal) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTExpr const* expr = ast_float_lit(&arena, 3.14, make_loc(1, 1, 0));
    Type const* result = type_check_float(&checker, expr);

    ASSERT_EQ(result->kind, TYPE_FLOAT);

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(check_string_literal) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTExpr const* expr = ast_string_lit(&arena, "hello", 5, make_loc(1, 1, 0));
    Type const* result = type_check_string(&checker, expr);

    ASSERT_EQ(result->kind, TYPE_STRING);

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(check_bool_literal) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTExpr const* expr_true = ast_bool_lit(&arena, true, make_loc(1, 1, 0));
    Type const* result_true = type_check_bool(&checker, expr_true);
    ASSERT_EQ(result_true->kind, TYPE_BOOL);

    ASTExpr const* expr_false = ast_bool_lit(&arena, false, make_loc(1, 1, 0));
    Type const* result_false = type_check_bool(&checker, expr_false);
    ASSERT_EQ(result_false->kind, TYPE_BOOL);

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(check_null_literal) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTExpr const* expr = ast_null_lit(&arena, make_loc(1, 1, 0));
    Type const* result = type_check_null(&checker, expr);

    ASSERT_EQ(result->kind, TYPE_NULL);

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(check_literal_generic) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    // Test type_check_literal dispatches correctly
    ASTExpr const* int_expr = ast_integer_lit(&arena, 42, make_loc(1, 1, 0));
    ASSERT_EQ(type_check_literal(&checker, int_expr)->kind, TYPE_INT);

    ASTExpr const* float_expr = ast_float_lit(&arena, 3.14, make_loc(1, 1, 0));
    ASSERT_EQ(type_check_literal(&checker, float_expr)->kind, TYPE_FLOAT);

    ASTExpr const* str_expr = ast_string_lit(&arena, "test", 4, make_loc(1, 1, 0));
    ASSERT_EQ(type_check_literal(&checker, str_expr)->kind, TYPE_STRING);

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Array Literal Type Checking Tests
// ============================================================================

TEST(check_array_literal_empty) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTExpr const* arr = ast_array_lit(&arena, nullptr, 0, make_loc(1, 1, 0));
    Type const* result = type_check_array_literal(&checker, arr);

    ASSERT_EQ(result->kind, TYPE_ARRAY);
    ASSERT_EQ(type_array_element(result)->kind, TYPE_UNKNOWN);
    ASSERT_FALSE(type_checker_has_errors(&checker));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(check_array_literal_integers) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTExpr** elements = static_cast<ASTExpr**>(arena_alloc(&arena, 3 * sizeof(ASTExpr*)));
    elements[0] = ast_integer_lit(&arena, 1, make_loc(1, 2, 1));
    elements[1] = ast_integer_lit(&arena, 2, make_loc(1, 5, 4));
    elements[2] = ast_integer_lit(&arena, 3, make_loc(1, 8, 7));

    ASTExpr const* arr = ast_array_lit(&arena, elements, 3, make_loc(1, 1, 0));
    Type const* result = type_check_array_literal(&checker, arr);

    ASSERT_EQ(result->kind, TYPE_ARRAY);
    ASSERT_EQ(type_array_element(result)->kind, TYPE_INT);

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(check_array_literal_mixed_numeric) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTExpr** elements = static_cast<ASTExpr**>(arena_alloc(&arena, 2 * sizeof(ASTExpr*)));
    elements[0] = ast_integer_lit(&arena, 1, make_loc(1, 2, 1));
    elements[1] = ast_float_lit(&arena, 2.5, make_loc(1, 5, 4));

    ASTExpr const* arr = ast_array_lit(&arena, elements, 2, make_loc(1, 1, 0));
    Type const* result = type_check_array_literal(&checker, arr);

    // Common type of int and float is float
    ASSERT_EQ(result->kind, TYPE_ARRAY);
    ASSERT_EQ(type_array_element(result)->kind, TYPE_FLOAT);

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(check_array_literal_incompatible) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTExpr** elements = static_cast<ASTExpr**>(arena_alloc(&arena, 2 * sizeof(ASTExpr*)));
    elements[0] = ast_integer_lit(&arena, 1, make_loc(1, 2, 1));
    elements[1] = ast_string_lit(&arena, "hello", 5, make_loc(1, 5, 4));

    ASTExpr const* arr = ast_array_lit(&arena, elements, 2, make_loc(1, 1, 0));
    Type const* result = type_check_array_literal(&checker, arr);

    // Heterogeneous literals retain an explicit union element type.
    ASSERT_EQ(result->kind, TYPE_ARRAY);
    ASSERT_EQ(type_array_element(result)->kind, TYPE_UNION);
    ASSERT_FALSE(type_checker_has_errors(&checker));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Binary Expression Type Checking Tests
// ============================================================================

TEST(check_binary_arithmetic) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTExpr* left = ast_integer_lit(&arena, 1, make_loc(1, 1, 0));
    ASTExpr* right = ast_integer_lit(&arena, 2, make_loc(1, 5, 4));
    ASTExpr const* add = ast_binary_expr(&arena, left, TOKEN_PLUS, right, make_loc(1, 1, 0));

    Type const* result = type_check_binary(&checker, add);
    ASSERT_EQ(result->kind, TYPE_INT);
    ASSERT_FALSE(type_checker_has_errors(&checker));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(check_binary_arithmetic_float) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTExpr* left = ast_integer_lit(&arena, 1, make_loc(1, 1, 0));
    ASTExpr* right = ast_float_lit(&arena, 2.5, make_loc(1, 5, 4));
    ASTExpr const* add = ast_binary_expr(&arena, left, TOKEN_PLUS, right, make_loc(1, 1, 0));

    Type const* result = type_check_binary(&checker, add);
    // int + float = float
    ASSERT_EQ(result->kind, TYPE_FLOAT);

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(check_binary_string_concat) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTExpr* left = ast_string_lit(&arena, "hello", 5, make_loc(1, 1, 0));
    ASTExpr* right = ast_string_lit(&arena, "world", 5, make_loc(1, 10, 9));
    ASTExpr const* concat = ast_binary_expr(&arena, left, TOKEN_PLUS, right, make_loc(1, 1, 0));

    Type const* result = type_check_binary(&checker, concat);
    ASSERT_EQ(result->kind, TYPE_STRING);

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(check_binary_comparison) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTExpr* left = ast_integer_lit(&arena, 1, make_loc(1, 1, 0));
    ASTExpr* right = ast_integer_lit(&arena, 2, make_loc(1, 5, 4));
    ASTExpr const* cmp = ast_binary_expr(&arena, left, TOKEN_LESS, right, make_loc(1, 1, 0));

    Type const* result = type_check_binary(&checker, cmp);
    ASSERT_EQ(result->kind, TYPE_BOOL);

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(check_binary_equality) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTExpr* left = ast_bool_lit(&arena, true, make_loc(1, 1, 0));
    ASTExpr* right = ast_bool_lit(&arena, false, make_loc(1, 8, 7));
    ASTExpr const* eq = ast_binary_expr(&arena, left, TOKEN_EQUAL, right, make_loc(1, 1, 0));

    Type const* result = type_check_binary(&checker, eq);
    ASSERT_EQ(result->kind, TYPE_BOOL);

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(check_binary_logical) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTExpr* left = ast_bool_lit(&arena, true, make_loc(1, 1, 0));
    ASTExpr* right = ast_bool_lit(&arena, false, make_loc(1, 9, 8));
    ASTExpr const* and_expr = ast_binary_expr(&arena, left, TOKEN_AND, right, make_loc(1, 1, 0));

    Type const* result = type_check_binary(&checker, and_expr);
    ASSERT_EQ(result->kind, TYPE_BOOL);

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(check_binary_invalid) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    // Can't add int and string
    ASTExpr* left = ast_integer_lit(&arena, 1, make_loc(1, 1, 0));
    ASTExpr* right = ast_string_lit(&arena, "hello", 5, make_loc(1, 5, 4));
    ASTExpr const* add = ast_binary_expr(&arena, left, TOKEN_PLUS, right, make_loc(1, 1, 0));

    Type const* result = type_check_binary(&checker, add);
    ASSERT_TRUE(type_is_error(result));
    ASSERT_TRUE(type_checker_has_errors(&checker));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Unary Expression Type Checking Tests
// ============================================================================

TEST(check_unary_negation) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTExpr* operand = ast_integer_lit(&arena, 42, make_loc(1, 2, 1));
    ASTExpr const* neg = ast_unary_expr(&arena, TOKEN_MINUS, operand, true, make_loc(1, 1, 0));

    Type const* result = type_check_unary(&checker, neg);
    ASSERT_EQ(result->kind, TYPE_INT);

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(check_unary_not) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTExpr* operand = ast_bool_lit(&arena, true, make_loc(1, 2, 1));
    ASTExpr const* not_expr = ast_unary_expr(&arena, TOKEN_NOT, operand, true, make_loc(1, 1, 0));

    Type const* result = type_check_unary(&checker, not_expr);
    ASSERT_EQ(result->kind, TYPE_BOOL);

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(check_unary_invalid) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    // Can't negate a string
    ASTExpr* operand = ast_string_lit(&arena, "hello", 5, make_loc(1, 2, 1));
    ASTExpr const* neg = ast_unary_expr(&arena, TOKEN_MINUS, operand, true, make_loc(1, 1, 0));

    Type const* result = type_check_unary(&checker, neg);
    ASSERT_TRUE(type_is_error(result));
    ASSERT_TRUE(type_checker_has_errors(&checker));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Ternary Expression Type Checking Tests
// ============================================================================

TEST(check_ternary) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTExpr* cond = ast_bool_lit(&arena, true, make_loc(1, 1, 0));
    ASTExpr* then_expr = ast_integer_lit(&arena, 1, make_loc(1, 8, 7));
    ASTExpr* else_expr = ast_integer_lit(&arena, 2, make_loc(1, 12, 11));
    ASTExpr const* ternary =
        ast_ternary_expr(&arena, cond, then_expr, else_expr, make_loc(1, 1, 0));

    Type const* result = type_check_ternary(&checker, ternary);
    ASSERT_EQ(result->kind, TYPE_INT);

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(check_ternary_mixed_numeric) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTExpr* cond = ast_bool_lit(&arena, true, make_loc(1, 1, 0));
    ASTExpr* then_expr = ast_integer_lit(&arena, 1, make_loc(1, 8, 7));
    ASTExpr* else_expr = ast_float_lit(&arena, 2.5, make_loc(1, 12, 11));
    ASTExpr const* ternary =
        ast_ternary_expr(&arena, cond, then_expr, else_expr, make_loc(1, 1, 0));

    Type const* result = type_check_ternary(&checker, ternary);
    // Common type is float
    ASSERT_EQ(result->kind, TYPE_FLOAT);

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(check_ternary_non_bool_cond) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTExpr* cond = ast_integer_lit(&arena, 1, make_loc(1, 1, 0));  // Not bool!
    ASTExpr* then_expr = ast_integer_lit(&arena, 1, make_loc(1, 5, 4));
    ASTExpr* else_expr = ast_integer_lit(&arena, 2, make_loc(1, 9, 8));
    ASTExpr const* ternary =
        ast_ternary_expr(&arena, cond, then_expr, else_expr, make_loc(1, 1, 0));

    type_check_ternary(&checker, ternary);
    ASSERT_TRUE(type_checker_has_errors(&checker));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Expression Type Checking (Integration)
// ============================================================================

TEST(check_expr_grouping) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTExpr* inner = ast_integer_lit(&arena, 42, make_loc(1, 2, 1));
    ASTExpr const* grouping = ast_grouping_expr(&arena, inner, make_loc(1, 1, 0));

    Type const* result = type_check_expr(&checker, grouping);
    ASSERT_EQ(result->kind, TYPE_INT);

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(check_expr_nested) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    // (1 + 2) * 3
    ASTExpr* one = ast_integer_lit(&arena, 1, make_loc(1, 2, 1));
    ASTExpr* two = ast_integer_lit(&arena, 2, make_loc(1, 6, 5));
    ASTExpr* add = ast_binary_expr(&arena, one, TOKEN_PLUS, two, make_loc(1, 1, 0));
    ASTExpr* group = ast_grouping_expr(&arena, add, make_loc(1, 1, 0));
    ASTExpr* three = ast_integer_lit(&arena, 3, make_loc(1, 12, 11));
    ASTExpr const* mul = ast_binary_expr(&arena, group, TOKEN_STAR, three, make_loc(1, 1, 0));

    Type const* result = type_check_expr(&checker, mul);
    ASSERT_EQ(result->kind, TYPE_INT);

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Parsed Expression Type Checking
// ============================================================================

TEST(check_parsed_literal) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTProgram const* prog = parse_source("42", &arena);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->stmt_count, 1);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    Type const* result = type_check_expr(&checker, expr);
    ASSERT_EQ(result->kind, TYPE_INT);

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(check_parsed_binary) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTProgram const* prog = parse_source("1 + 2.5", &arena);
    ASSERT_NE(prog, nullptr);
    ASSERT_EQ(prog->stmt_count, 1);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    Type const* result = type_check_expr(&checker, expr);
    ASSERT_EQ(result->kind, TYPE_FLOAT);

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(check_parsed_comparison) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTProgram const* prog = parse_source("1 < 2", &arena);
    ASSERT_NE(prog, nullptr);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    Type const* result = type_check_expr(&checker, expr);
    ASSERT_EQ(result->kind, TYPE_BOOL);

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(check_parsed_logical) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTProgram const* prog = parse_source("true && false", &arena);
    ASSERT_NE(prog, nullptr);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    Type const* result = type_check_expr(&checker, expr);
    ASSERT_EQ(result->kind, TYPE_BOOL);

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(check_parsed_ternary) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTProgram const* prog = parse_source("true ? 1 : 2", &arena);
    ASSERT_NE(prog, nullptr);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    Type const* result = type_check_expr(&checker, expr);
    ASSERT_EQ(result->kind, TYPE_INT);

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(check_parsed_array) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTProgram const* prog = parse_source("[1, 2, 3]", &arena);
    ASSERT_NE(prog, nullptr);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    Type const* result = type_check_expr(&checker, expr);
    ASSERT_EQ(result->kind, TYPE_ARRAY);
    ASSERT_EQ(type_array_element(result)->kind, TYPE_INT);

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

static SymbolTable* create_std_array_test_symbols(TypeContext* types) {
    SymbolTable* symbols = symbol_table_create();
    if (!symbols) return nullptr;

    SourceLocation const loc = source_location_create("<test>", 0, 0, 0);
    Symbol* module = symbol_table_define(symbols, "arrays", SYMBOL_MODULE,
                                         SYMBOL_FLAG_BUILTIN | SYMBOL_FLAG_IMPORTED, loc);
    if (!module) {
        symbol_table_destroy(symbols);
        return nullptr;
    }
    module->module_path = "std.array";

    Symbol* push = symbol_table_define(symbols, "_array_push", SYMBOL_FUNCTION,
                                       SYMBOL_FLAG_BUILTIN | SYMBOL_FLAG_EXPORTED, loc);
    if (!push) {
        symbol_table_destroy(symbols);
        return nullptr;
    }
    Type* params[] = {
        type_array(types, type_any(types), -1),
        type_any(types),
    };
    symbol_set_type(push, type_function(types, params, 2,
                                        type_array(types, type_any(types), -1), false));
    symbol_mark_initialized(push);
    return symbols;
}

static bool check_valid_array_push_type_contract(TypeContext* types, Arena* arena) {
    SymbolTable* symbols = create_std_array_test_symbols(types);
    ASSERT_NE(symbols, nullptr);
    TypeChecker checker;
    type_checker_init(&checker, types, symbols, arena);

    ASTProgram const* valid_program = parse_source("arrays.push([1, 2], 3)", arena);
    ASSERT_NE(valid_program, nullptr);
    Type const* valid_type =
        type_check_expr(&checker, valid_program->statements[0]->as.expression.expr);
    ASSERT_EQ(valid_type->kind, TYPE_ARRAY);
    ASSERT_EQ(type_array_element(valid_type)->kind, TYPE_INT);
    ASSERT_EQ(checker.error_count, 0);

    ASTProgram const* inferred_program = parse_source("arrays.push([], \"vj\")", arena);
    ASSERT_NE(inferred_program, nullptr);
    Type const* inferred_type =
        type_check_expr(&checker, inferred_program->statements[0]->as.expression.expr);
    ASSERT_EQ(inferred_type->kind, TYPE_ARRAY);
    ASSERT_EQ(type_array_element(inferred_type)->kind, TYPE_STRING);
    ASSERT_EQ(checker.error_count, 0);

    type_checker_destroy(&checker);
    symbol_table_destroy(symbols);
    return true;
}

static bool check_invalid_array_push_type_contract(TypeContext* types, Arena* arena) {
    SymbolTable* symbols = create_std_array_test_symbols(types);
    ASSERT_NE(symbols, nullptr);
    TypeChecker invalid_checker;
    type_checker_init(&invalid_checker, types, symbols, arena);
    ASTProgram const* invalid_program = parse_source(
        "arrays.push([1, 2], \"wrong\")", arena);
    ASSERT_NE(invalid_program, nullptr);
    Type const* invalid_type =
        type_check_expr(&invalid_checker, invalid_program->statements[0]->as.expression.expr);
    ASSERT_EQ(invalid_type->kind, TYPE_ERROR);
    ASSERT_TRUE(type_checker_has_errors(&invalid_checker));

    type_checker_destroy(&invalid_checker);
    symbol_table_destroy(symbols);
    return true;
}

TEST(check_public_array_push_type_contract) {
    Arena arena;
    arena_init(&arena, 16384);
    TypeContext types;
    type_context_init(&types, &arena);

    ASSERT_TRUE(check_valid_array_push_type_contract(&types, &arena));
    ASSERT_TRUE(check_invalid_array_push_type_contract(&types, &arena));

    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(check_match_guard_condition_type) {
    Arena arena;
    arena_init(&arena, 16384);
    TypeContext types;
    type_context_init(&types, &arena);

    TypeChecker valid_checker;
    type_checker_init(&valid_checker, &types, nullptr, &arena);
    ASTProgram const* valid_program = parse_source("match 1 { 1 if true => 10, _ => 0 }", &arena);
    ASSERT_NE(valid_program, nullptr);
    ASTExpr const* valid_match = valid_program->statements[0]->as.expression.expr;
    ASSERT_EQ(type_check_expr(&valid_checker, valid_match)->kind, TYPE_INT);
    ASSERT_EQ(valid_checker.error_count, 0);

    TypeChecker invalid_checker;
    type_checker_init(&invalid_checker, &types, nullptr, &arena);
    ASTProgram const* invalid_program = parse_source("match 1 { 1 if 42 => 10, _ => 0 }", &arena);
    ASSERT_NE(invalid_program, nullptr);
    ASTExpr const* invalid_match = invalid_program->statements[0]->as.expression.expr;
    (void)type_check_expr(&invalid_checker, invalid_match);
    ASSERT(invalid_checker.error_count > 0);

    type_checker_destroy(&valid_checker);
    type_checker_destroy(&invalid_checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(check_union_common_field_access) {
    // Full program registration for struct unions is owned by the semantic
    // analyzer + `vjc --check` contract
    // (`tests/misc/testUnionCommonFieldAccessContract.vj`). Here we unit-check
    // the member-access helper surface with prebuilt TYPE_UNION receivers.
    Arena arena;
    arena_init(&arena, 65536);
    TypeContext types;
    type_context_init(&types, &arena);

    TypeField left_fields[] = {
        {"tag", 3, type_string(&types), false, false},
        {"left", 4, type_int(&types), false, false},
    };
    Type* left = type_struct(&types, "TaggedLeft", 10, left_fields, 2);

    TypeField right_fields[] = {
        {"tag", 3, type_string(&types), false, false},
        {"right", 5, type_string(&types), false, false},
    };
    Type* right = type_struct(&types, "TaggedRight", 11, right_fields, 2);

    Type* variants[2] = {left, right};
    Type* union_type = type_union(&types, variants, 2, nullptr, 0);
    ASSERT_NE(union_type, nullptr);

    SymbolTable* symbols = symbol_table_create();
    ASSERT_NE(symbols, nullptr);
    TypeChecker checker;
    ASSERT_TRUE(type_checker_init(&checker, &types, symbols, &arena));

    SourceLocation const loc = source_location_create("<test>", 1, 1, 0);
    Symbol* value_sym =
        symbol_table_define(symbols, "value", SYMBOL_PARAMETER, 0, loc);
    ASSERT_NE(value_sym, nullptr);
    symbol_set_type(value_sym, union_type);
    symbol_mark_initialized(value_sym);

    ASTExpr* object = ast_identifier(&arena, "value", 5, make_loc(1, 1, 0));
    ASTExpr* tag_access = ast_member_expr(&arena, object, "tag", 3, make_loc(1, 7, 6));
    Type const* tag_type = type_check_member(&checker, tag_access);
    ASSERT_NE(tag_type, nullptr);
    ASSERT_EQ(tag_type->kind, TYPE_STRING);
    ASSERT_EQ(checker.error_count, 0);

    ASTExpr* left_object = ast_identifier(&arena, "value", 5, make_loc(1, 1, 0));
    ASTExpr* left_access = ast_member_expr(&arena, left_object, "left", 4, make_loc(1, 7, 6));
    Type const* left_type = type_check_member(&checker, left_access);
    ASSERT_EQ(left_type->kind, TYPE_ERROR);
    ASSERT(checker.error_count > 0);

    type_checker_destroy(&checker);
    symbol_table_destroy(symbols);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Error Handling Tests
// ============================================================================

TEST(error_tracking) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASSERT_FALSE(type_checker_has_errors(&checker));
    ASSERT_EQ(type_checker_error_count(&checker), 0);

    type_checker_add_error(&checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                          "Test error", make_loc(1, 1, 0), nullptr, nullptr);

    ASSERT_TRUE(type_checker_has_errors(&checker));
    ASSERT_EQ(type_checker_error_count(&checker), 1);

    const TypeError* err = type_checker_get_error(&checker, 0);
    ASSERT_NE(err, nullptr);
    ASSERT(strcmp(err->message, "Test error") == 0);

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Utility Function Tests
// ============================================================================

TEST(type_is_arithmetic_test) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);

    ASSERT_TRUE(type_is_arithmetic(type_int(&types)));
    ASSERT_TRUE(type_is_arithmetic(type_float(&types)));
    ASSERT_FALSE(type_is_arithmetic(type_string(&types)));
    ASSERT_FALSE(type_is_arithmetic(type_bool(&types)));

    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(type_is_comparable_test) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);

    ASSERT_TRUE(type_is_comparable(type_int(&types)));
    ASSERT_TRUE(type_is_comparable(type_float(&types)));
    ASSERT_TRUE(type_is_comparable(type_string(&types)));
    ASSERT_FALSE(type_is_comparable(type_bool(&types)));

    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(type_is_logical_test) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);

    ASSERT_TRUE(type_is_logical(type_bool(&types)));
    ASSERT_FALSE(type_is_logical(type_int(&types)));
    ASSERT_FALSE(type_is_logical(type_string(&types)));

    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Main
// ============================================================================

static void run_checker_initialization_tests(void) {
    RUN_TEST(checker_init);
    RUN_TEST(checker_init_null);
    RUN_TEST(checker_reset);
    RUN_TEST(private_builtin_rejected_from_project_source);
    RUN_TEST(private_builtin_rejects_stdlib_directory_spoofing);
    RUN_TEST(private_builtin_accepts_owning_module);
    RUN_TEST(private_builtin_rejects_different_stdlib_owner);
}

static void run_checker_literal_tests(void) {
    RUN_TEST(check_integer_literal);
    RUN_TEST(check_float_literal);
    RUN_TEST(check_string_literal);
    RUN_TEST(check_bool_literal);
    RUN_TEST(check_null_literal);
    RUN_TEST(check_literal_generic);
    RUN_TEST(check_array_literal_empty);
    RUN_TEST(check_array_literal_integers);
    RUN_TEST(check_array_literal_mixed_numeric);
    RUN_TEST(check_array_literal_incompatible);
}

static void run_checker_expression_tests(void) {
    RUN_TEST(check_binary_arithmetic);
    RUN_TEST(check_binary_arithmetic_float);
    RUN_TEST(check_binary_string_concat);
    RUN_TEST(check_binary_comparison);
    RUN_TEST(check_binary_equality);
    RUN_TEST(check_binary_logical);
    RUN_TEST(check_binary_invalid);
    RUN_TEST(check_unary_negation);
    RUN_TEST(check_unary_not);
    RUN_TEST(check_unary_invalid);
}

static void run_checker_ternary_tests(void) {
    RUN_TEST(check_ternary);
    RUN_TEST(check_ternary_mixed_numeric);
    RUN_TEST(check_ternary_non_bool_cond);
}

static void run_checker_parsed_and_utility_tests(void) {
    RUN_TEST(check_expr_grouping);
    RUN_TEST(check_expr_nested);
    RUN_TEST(check_parsed_literal);
    RUN_TEST(check_parsed_binary);
    RUN_TEST(check_parsed_comparison);
    RUN_TEST(check_parsed_logical);
    RUN_TEST(check_parsed_ternary);
    RUN_TEST(check_parsed_array);
}

static void run_checker_contract_tests(void) {
    RUN_TEST(check_public_array_push_type_contract);
    RUN_TEST(check_match_guard_condition_type);
    RUN_TEST(check_union_common_field_access);
}

static void run_checker_error_and_utility_tests(void) {
    RUN_TEST(error_tracking);
    RUN_TEST(type_is_arithmetic_test);
    RUN_TEST(type_is_comparable_test);
    RUN_TEST(type_is_logical_test);
}

TEST(function_recheck_removes_only_owned_call_fact) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    auto* symbols = symbol_table_create();
    TypeChecker checker;
    ASSERT_TRUE(type_checker_init(&checker, &types, symbols, &arena));
    auto* program = parse_source("func first() -> void {} func second() -> void {}", &arena);
    ASSERT_TRUE(program && program->decl_count == 2);
    const auto* first = &program->declarations[0]->as.func;
    const auto* second = &program->declarations[1]->as.func;
    const auto loc = make_loc(1, 1, 0);
    const auto* expression = ast_identifier(&arena, "call", 4, loc);
    std::vector<CheckedCallFact> facts{
        {expression, first, nullptr, nullptr},
        {expression, second, nullptr, nullptr},
    };
    std::unordered_set<CheckedCallFactKey, CheckedCallFactKeyHash> keys{
        {expression, first}, {expression, second},
    };
    type_checker_set_checked_call_facts(&checker, &facts, &keys);
    ASSERT_TRUE(type_check_func_decl(&checker, first, loc));
    ASSERT_EQ(facts.size(), 1u);
    ASSERT_EQ(facts.front().caller, second);
    ASSERT_EQ(keys.size(), 1u);
    ASSERT_TRUE(keys.contains({expression, second}));
    type_checker_destroy(&checker);
    symbol_table_destroy(symbols);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

int main(int argc, char** argv) {
    if (argc == 2 && std::strcmp(argv[1], "function_recheck_removes_only_owned_call_fact") == 0)
        return test_function_recheck_removes_only_owned_call_fact() ? 0 : 1;
    printf("Running Type Checker Tests\n");
    printf("==========================\n\n");

    run_checker_initialization_tests();
    run_checker_literal_tests();
    run_checker_expression_tests();
    run_checker_ternary_tests();
    run_checker_parsed_and_utility_tests();
    run_checker_contract_tests();
    run_checker_error_and_utility_tests();
    RUN_TEST(function_recheck_removes_only_owned_call_fact);

    printf("\n==========================\n");
    printf("Tests passed: %d\n", tests_passed);
    printf("Tests failed: %d\n", tests_failed);
    printf("Total: %d\n", tests_passed + tests_failed);

    return tests_failed > 0 ? 1 : 0;
}
#include "vj/ast.hpp"

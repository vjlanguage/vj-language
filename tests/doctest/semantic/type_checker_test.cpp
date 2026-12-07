/**
 * @file test_type_checker.cpp
 * @brief Unit tests for the type checker
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 */

#include "doctest/doctest.h"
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

#include "parser/llstar_test_helpers.h"

#include <cstdio>
#include <cstring>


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

TEST_CASE("type_checker_checker_init") {
    Arena arena;
    arena_init(&arena, 4096);

    TypeContext types;
    type_context_init(&types, &arena);

    TypeChecker checker;
    REQUIRE_UNARY(type_checker_init(&checker, &types, nullptr, &arena));
    REQUIRE((checker.error_count) == (0));
    REQUIRE((checker.expressions_checked) == (0));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_checker_checker_init_null") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);

    TypeChecker checker;
    REQUIRE_FALSE(type_checker_init(nullptr, &types, nullptr, &arena));
    REQUIRE_FALSE(type_checker_init(&checker, nullptr, nullptr, &arena));
    REQUIRE_FALSE(type_checker_init(&checker, &types, nullptr, nullptr));

    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_checker_type_resolution_null_context_returns_without_dereference") {
    CHECK(type_checker_resolve_type(nullptr, "int", 3) == nullptr);
    CHECK(type_checker_resolve_type_expr(nullptr, nullptr) == nullptr);
    CHECK(type_binary_result(nullptr, static_cast<VJTokenType>(0), nullptr, nullptr) == nullptr);
    CHECK(type_unary_result(nullptr, static_cast<VJTokenType>(0), nullptr) == nullptr);

    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    REQUIRE(type_context_init(&types, &arena));
    TypeChecker checker;
    REQUIRE(type_checker_init(&checker, &types, nullptr, &arena));

    CHECK(type_checker_resolve_type(&checker, nullptr, 0) == type_error(&types));
    CHECK(type_checker_resolve_type_expr(&checker, nullptr) == type_error(&types));
    CHECK(type_binary_result(&checker, static_cast<VJTokenType>(0), nullptr, nullptr) == type_error(&types));
    CHECK(type_unary_result(&checker, static_cast<VJTokenType>(0), nullptr) == type_error(&types));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

TEST_CASE("type_checker_generic_type_parameter_shadows_builtin_type") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    REQUIRE(type_context_init(&types, &arena));

    TypeChecker checker;
    REQUIRE(type_checker_init(&checker, &types, nullptr, &arena));
    const char* names[] = {"string"};
    const size_t name_lengths[] = {6};
    GenericContext* const generic =
        type_checker_enter_generic(&checker, names, name_lengths, nullptr, 1);
    REQUIRE(generic != nullptr);

    Type* const parameter_type = type_checker_lookup_type_param(&checker, "string", 6);
    REQUIRE(parameter_type != nullptr);
    CHECK(type_checker_resolve_type(&checker, "string", 6) == parameter_type);

    type_checker_exit_generic(&checker);
    CHECK(type_checker_resolve_type(&checker, "string", 6) == type_string(&types));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

TEST_CASE("type_checker_checker_reset") {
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

    REQUIRE((checker.expressions_checked) == (0));
    REQUIRE((checker.literals_checked) == (0));
    REQUIRE((checker.error_count) == (0));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_checker_private_builtin_rejected_from_project_source") {
    REQUIRE_UNARY(check_private_builtin_access("/workspace/app/main.vj", false));
}

TEST_CASE("type_checker_private_builtin_rejects_stdlib_directory_spoofing") {
    REQUIRE_UNARY(check_private_builtin_access("/tmp/stdlib/array.vj", false));
}

TEST_CASE("type_checker_private_builtin_accepts_owning_module") {
    REQUIRE_UNARY(check_private_builtin_access("/workspace/engine/vj/cpp/std/array.vj", true));
}

TEST_CASE("type_checker_private_builtin_rejects_different_stdlib_owner") {
    REQUIRE_UNARY(check_private_builtin_access("/workspace/engine/vj/cpp/std/json.vj", false));
}

// ============================================================================
// Literal Type Checking Tests
// ============================================================================

TEST_CASE("type_checker_check_integer_literal") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTExpr const* expr = ast_integer_lit(&arena, 42, make_loc(1, 1, 0));
    Type const* result = type_check_integer(&checker, expr);

    REQUIRE((result->kind) == (TYPE_INT));
    REQUIRE((checker.literals_checked) == (1));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_checker_check_float_literal") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTExpr const* expr = ast_float_lit(&arena, 3.14, make_loc(1, 1, 0));
    Type const* result = type_check_float(&checker, expr);

    REQUIRE((result->kind) == (TYPE_FLOAT));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_checker_check_string_literal") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTExpr const* expr = ast_string_lit(&arena, "hello", 5, make_loc(1, 1, 0));
    Type const* result = type_check_string(&checker, expr);

    REQUIRE((result->kind) == (TYPE_STRING));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_checker_check_bool_literal") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTExpr const* expr_true = ast_bool_lit(&arena, true, make_loc(1, 1, 0));
    Type const* result_true = type_check_bool(&checker, expr_true);
    REQUIRE((result_true->kind) == (TYPE_BOOL));

    ASTExpr const* expr_false = ast_bool_lit(&arena, false, make_loc(1, 1, 0));
    Type const* result_false = type_check_bool(&checker, expr_false);
    REQUIRE((result_false->kind) == (TYPE_BOOL));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_checker_check_null_literal") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTExpr const* expr = ast_null_lit(&arena, make_loc(1, 1, 0));
    Type const* result = type_check_null(&checker, expr);

    REQUIRE((result->kind) == (TYPE_NULL));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_checker_check_literal_generic") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    // Test type_check_literal dispatches correctly
    ASTExpr const* int_expr = ast_integer_lit(&arena, 42, make_loc(1, 1, 0));
    REQUIRE((type_check_literal(&checker, int_expr)->kind) == (TYPE_INT));

    ASTExpr const* float_expr = ast_float_lit(&arena, 3.14, make_loc(1, 1, 0));
    REQUIRE((type_check_literal(&checker, float_expr)->kind) == (TYPE_FLOAT));

    ASTExpr const* str_expr = ast_string_lit(&arena, "test", 4, make_loc(1, 1, 0));
    REQUIRE((type_check_literal(&checker, str_expr)->kind) == (TYPE_STRING));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

// ============================================================================
// Array Literal Type Checking Tests
// ============================================================================

TEST_CASE("type_checker_check_array_literal_empty") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTExpr const* arr = ast_array_lit(&arena, nullptr, 0, make_loc(1, 1, 0));
    Type const* result = type_check_array_literal(&checker, arr);

    REQUIRE((result->kind) == (TYPE_ARRAY));
    REQUIRE((type_array_element(result)->kind) == (TYPE_UNKNOWN));
    REQUIRE_FALSE(type_checker_has_errors(&checker));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_checker_check_array_literal_integers") {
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

    REQUIRE((result->kind) == (TYPE_ARRAY));
    REQUIRE((type_array_element(result)->kind) == (TYPE_INT));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_checker_check_array_literal_mixed_numeric") {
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
    REQUIRE((result->kind) == (TYPE_ARRAY));
    REQUIRE((type_array_element(result)->kind) == (TYPE_FLOAT));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_checker_check_array_literal_incompatible") {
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
    REQUIRE((result->kind) == (TYPE_ARRAY));
    REQUIRE((type_array_element(result)->kind) == (TYPE_UNION));
    REQUIRE_FALSE(type_checker_has_errors(&checker));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

// ============================================================================
// Binary Expression Type Checking Tests
// ============================================================================

TEST_CASE("type_checker_check_binary_arithmetic") {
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
    REQUIRE((result->kind) == (TYPE_INT));
    REQUIRE_FALSE(type_checker_has_errors(&checker));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_checker_check_binary_arithmetic_float") {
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
    REQUIRE((result->kind) == (TYPE_FLOAT));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_checker_check_binary_string_concat") {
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
    REQUIRE((result->kind) == (TYPE_STRING));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_checker_check_binary_comparison") {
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
    REQUIRE((result->kind) == (TYPE_BOOL));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_checker_check_binary_equality") {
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
    REQUIRE((result->kind) == (TYPE_BOOL));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_checker_check_binary_logical") {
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
    REQUIRE((result->kind) == (TYPE_BOOL));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_checker_check_binary_invalid") {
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
    REQUIRE_UNARY(type_is_error(result));
    REQUIRE_UNARY(type_checker_has_errors(&checker));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

// ============================================================================
// Unary Expression Type Checking Tests
// ============================================================================

TEST_CASE("type_checker_check_unary_negation") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTExpr* operand = ast_integer_lit(&arena, 42, make_loc(1, 2, 1));
    ASTExpr const* neg = ast_unary_expr(&arena, TOKEN_MINUS, operand, true, make_loc(1, 1, 0));

    Type const* result = type_check_unary(&checker, neg);
    REQUIRE((result->kind) == (TYPE_INT));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_checker_check_unary_not") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTExpr* operand = ast_bool_lit(&arena, true, make_loc(1, 2, 1));
    ASTExpr const* not_expr = ast_unary_expr(&arena, TOKEN_NOT, operand, true, make_loc(1, 1, 0));

    Type const* result = type_check_unary(&checker, not_expr);
    REQUIRE((result->kind) == (TYPE_BOOL));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_checker_check_unary_invalid") {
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
    REQUIRE_UNARY(type_is_error(result));
    REQUIRE_UNARY(type_checker_has_errors(&checker));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

// ============================================================================
// Ternary Expression Type Checking Tests
// ============================================================================

TEST_CASE("type_checker_check_ternary") {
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
    REQUIRE((result->kind) == (TYPE_INT));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_checker_check_ternary_mixed_numeric") {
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
    REQUIRE((result->kind) == (TYPE_FLOAT));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_checker_check_ternary_non_bool_cond") {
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
    REQUIRE_UNARY(type_checker_has_errors(&checker));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

// ============================================================================
// Expression Type Checking (Integration)
// ============================================================================

TEST_CASE("type_checker_check_expr_grouping") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTExpr* inner = ast_integer_lit(&arena, 42, make_loc(1, 2, 1));
    ASTExpr const* grouping = ast_grouping_expr(&arena, inner, make_loc(1, 1, 0));

    Type const* result = type_check_expr(&checker, grouping);
    REQUIRE((result->kind) == (TYPE_INT));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_checker_check_expr_nested") {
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
    REQUIRE((result->kind) == (TYPE_INT));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

// ============================================================================
// Parsed Expression Type Checking
// ============================================================================

TEST_CASE("type_checker_check_parsed_literal") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTProgram const* prog = parse_source("42", &arena);
    REQUIRE((prog) != (nullptr));
    REQUIRE((prog->stmt_count) == (1));

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    Type const* result = type_check_expr(&checker, expr);
    REQUIRE((result->kind) == (TYPE_INT));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_checker_check_parsed_binary") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTProgram const* prog = parse_source("1 + 2.5", &arena);
    REQUIRE((prog) != (nullptr));
    REQUIRE((prog->stmt_count) == (1));

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    Type const* result = type_check_expr(&checker, expr);
    REQUIRE((result->kind) == (TYPE_FLOAT));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_checker_check_parsed_comparison") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTProgram const* prog = parse_source("1 < 2", &arena);
    REQUIRE((prog) != (nullptr));

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    Type const* result = type_check_expr(&checker, expr);
    REQUIRE((result->kind) == (TYPE_BOOL));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_checker_check_parsed_logical") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTProgram const* prog = parse_source("true && false", &arena);
    REQUIRE((prog) != (nullptr));

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    Type const* result = type_check_expr(&checker, expr);
    REQUIRE((result->kind) == (TYPE_BOOL));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_checker_check_parsed_ternary") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTProgram const* prog = parse_source("true ? 1 : 2", &arena);
    REQUIRE((prog) != (nullptr));

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    Type const* result = type_check_expr(&checker, expr);
    REQUIRE((result->kind) == (TYPE_INT));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_checker_check_parsed_array") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    ASTProgram const* prog = parse_source("[1, 2, 3]", &arena);
    REQUIRE((prog) != (nullptr));

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    Type const* result = type_check_expr(&checker, expr);
    REQUIRE((result->kind) == (TYPE_ARRAY));
    REQUIRE((type_array_element(result)->kind) == (TYPE_INT));

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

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
    REQUIRE((symbols) != (nullptr));
    TypeChecker checker;
    type_checker_init(&checker, types, symbols, arena);

    ASTProgram const* valid_program = parse_source("arrays.push([1, 2], 3)", arena);
    REQUIRE((valid_program) != (nullptr));
    Type const* valid_type =
        type_check_expr(&checker, valid_program->statements[0]->as.expression.expr);
    REQUIRE((valid_type->kind) == (TYPE_ARRAY));
    REQUIRE((type_array_element(valid_type)->kind) == (TYPE_INT));
    REQUIRE((checker.error_count) == (0));

    ASTProgram const* inferred_program = parse_source("arrays.push([], \"vj\")", arena);
    REQUIRE((inferred_program) != (nullptr));
    Type const* inferred_type =
        type_check_expr(&checker, inferred_program->statements[0]->as.expression.expr);
    REQUIRE((inferred_type->kind) == (TYPE_ARRAY));
    REQUIRE((type_array_element(inferred_type)->kind) == (TYPE_STRING));
    REQUIRE((checker.error_count) == (0));

    type_checker_destroy(&checker);
    symbol_table_destroy(symbols);
    return true;
}

static bool check_invalid_array_push_type_contract(TypeContext* types, Arena* arena) {
    SymbolTable* symbols = create_std_array_test_symbols(types);
    REQUIRE((symbols) != (nullptr));
    TypeChecker invalid_checker;
    type_checker_init(&invalid_checker, types, symbols, arena);
    ASTProgram const* invalid_program = parse_source(
        "arrays.push([1, 2], \"wrong\")", arena);
    REQUIRE((invalid_program) != (nullptr));
    Type const* invalid_type =
        type_check_expr(&invalid_checker, invalid_program->statements[0]->as.expression.expr);
    REQUIRE((invalid_type->kind) == (TYPE_ERROR));
    REQUIRE_UNARY(type_checker_has_errors(&invalid_checker));

    type_checker_destroy(&invalid_checker);
    symbol_table_destroy(symbols);
    return true;
}

TEST_CASE("type_checker_check_public_array_push_type_contract") {
    Arena arena;
    arena_init(&arena, 16384);
    TypeContext types;
    type_context_init(&types, &arena);

    REQUIRE_UNARY(check_valid_array_push_type_contract(&types, &arena));
    REQUIRE_UNARY(check_invalid_array_push_type_contract(&types, &arena));

    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_checker_check_match_guard_condition_type") {
    Arena arena;
    arena_init(&arena, 16384);
    TypeContext types;
    type_context_init(&types, &arena);

    TypeChecker valid_checker;
    type_checker_init(&valid_checker, &types, nullptr, &arena);
    ASTProgram const* valid_program = parse_source("match 1 { 1 if true => 10, _ => 0 }", &arena);
    REQUIRE((valid_program) != (nullptr));
    ASTExpr const* valid_match = valid_program->statements[0]->as.expression.expr;
    REQUIRE((type_check_expr(&valid_checker, valid_match)->kind) == (TYPE_INT));
    REQUIRE((valid_checker.error_count) == (0));

    TypeChecker invalid_checker;
    type_checker_init(&invalid_checker, &types, nullptr, &arena);
    ASTProgram const* invalid_program = parse_source("match 1 { 1 if 42 => 10, _ => 0 }", &arena);
    REQUIRE((invalid_program) != (nullptr));
    ASTExpr const* invalid_match = invalid_program->statements[0]->as.expression.expr;
    (void)type_check_expr(&invalid_checker, invalid_match);
    REQUIRE_UNARY(invalid_checker.error_count > 0);

    type_checker_destroy(&valid_checker);
    type_checker_destroy(&invalid_checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_checker_check_union_common_field_access") {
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
    REQUIRE((union_type) != (nullptr));

    SymbolTable* symbols = symbol_table_create();
    REQUIRE((symbols) != (nullptr));
    TypeChecker checker;
    REQUIRE_UNARY(type_checker_init(&checker, &types, symbols, &arena));

    SourceLocation const loc = source_location_create("<test>", 1, 1, 0);
    Symbol* value_sym =
        symbol_table_define(symbols, "value", SYMBOL_PARAMETER, 0, loc);
    REQUIRE((value_sym) != (nullptr));
    symbol_set_type(value_sym, union_type);
    symbol_mark_initialized(value_sym);

    ASTExpr* object = ast_identifier(&arena, "value", 5, make_loc(1, 1, 0));
    ASTExpr* tag_access = ast_member_expr(&arena, object, "tag", 3, make_loc(1, 7, 6));
    Type const* tag_type = type_check_member(&checker, tag_access);
    REQUIRE((tag_type) != (nullptr));
    REQUIRE((tag_type->kind) == (TYPE_STRING));
    REQUIRE((checker.error_count) == (0));

    ASTExpr* left_object = ast_identifier(&arena, "value", 5, make_loc(1, 1, 0));
    ASTExpr* left_access = ast_member_expr(&arena, left_object, "left", 4, make_loc(1, 7, 6));
    Type const* left_type = type_check_member(&checker, left_access);
    REQUIRE((left_type->kind) == (TYPE_ERROR));
    REQUIRE_UNARY(checker.error_count > 0);

    type_checker_destroy(&checker);
    symbol_table_destroy(symbols);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

// ============================================================================
// Error Handling Tests
// ============================================================================

TEST_CASE("type_checker_error_tracking") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeChecker checker;
    type_checker_init(&checker, &types, nullptr, &arena);

    REQUIRE_FALSE(type_checker_has_errors(&checker));
    REQUIRE((type_checker_error_count(&checker)) == (0));

    type_checker_add_error(&checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                          "Test error", make_loc(1, 1, 0), nullptr, nullptr);

    REQUIRE_UNARY(type_checker_has_errors(&checker));
    REQUIRE((type_checker_error_count(&checker)) == (1));

    const TypeError* err = type_checker_get_error(&checker, 0);
    REQUIRE((err) != (nullptr));
    REQUIRE_UNARY(strcmp(err->message, "Test error") == 0);

    type_checker_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

// ============================================================================
// Utility Function Tests
// ============================================================================

TEST_CASE("type_checker_type_is_arithmetic_test") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);

    REQUIRE_UNARY(type_is_arithmetic(type_int(&types)));
    REQUIRE_UNARY(type_is_arithmetic(type_float(&types)));
    REQUIRE_FALSE(type_is_arithmetic(type_string(&types)));
    REQUIRE_FALSE(type_is_arithmetic(type_bool(&types)));

    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_checker_type_is_comparable_test") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);

    REQUIRE_UNARY(type_is_comparable(type_int(&types)));
    REQUIRE_UNARY(type_is_comparable(type_float(&types)));
    REQUIRE_UNARY(type_is_comparable(type_string(&types)));
    REQUIRE_FALSE(type_is_comparable(type_bool(&types)));

    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_checker_type_is_logical_test") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);

    REQUIRE_UNARY(type_is_logical(type_bool(&types)));
    REQUIRE_FALSE(type_is_logical(type_int(&types)));
    REQUIRE_FALSE(type_is_logical(type_string(&types)));

    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

// ============================================================================
// Main
// ============================================================================

TEST_CASE("type_checker_function_recheck_removes_only_owned_call_fact") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    auto* symbols = symbol_table_create();
    TypeChecker checker;
    REQUIRE_UNARY(type_checker_init(&checker, &types, symbols, &arena));
    auto* program = parse_source("func first() -> void {} func second() -> void {}", &arena);
    REQUIRE_UNARY(program && program->decl_count == 2);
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
    REQUIRE_UNARY(type_check_func_decl(&checker, first, loc));
    REQUIRE((facts.size()) == (1u));
    REQUIRE((facts.front().caller) == (second));
    REQUIRE((keys.size()) == (1u));
    REQUIRE_UNARY(keys.contains({expression, second}));
    type_checker_destroy(&checker);
    symbol_table_destroy(symbols);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

#include "vj/ast.hpp"

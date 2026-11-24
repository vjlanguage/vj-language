/**
 * @file test_type_infer.cpp
 * @brief Unit tests for the type inference framework
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 */

#include <doctest/doctest.h>

#include "vj/token.hpp"
#include "vj/type_infer.hpp"
#include "vj/arena.hpp"
#include "vj/type.hpp"
#include "vj/type_view.hpp"
using enum TypeKind;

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

// ============================================================================
// Initialization Tests
// ============================================================================

TEST_CASE("infer_init") {
    Arena arena;
    arena_init(&arena, 4096);

    TypeContext types;
    type_context_init(&types, &arena);
    vj::TypeContextGuard types_guard(&types);

    TypeInferContext ctx;
    CHECK(type_infer_init(&ctx, &types, &arena));
    CHECK((ctx.constraint_count) == (0));
    CHECK((ctx.error_count) == (0));
    CHECK_FALSE(type_infer_has_errors(&ctx));

    type_infer_destroy(&ctx);
    arena_destroy_contents(&arena);
}

TEST_CASE("infer_init_null") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);

    TypeInferContext ctx;
    CHECK_FALSE(type_infer_init(nullptr, &types, &arena));
    CHECK_FALSE(type_infer_init(&ctx, nullptr, &arena));
    CHECK_FALSE(type_infer_init(&ctx, &types, nullptr));

    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

TEST_CASE("infer_reset") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    // Add some state
    type_infer_fresh_var(&ctx);
    type_infer_constrain_equal(&ctx, type_int(&types), type_int(&types),
                              make_loc(1, 1, 0));

    CHECK((ctx.constraint_count) == (1));
    CHECK((ctx.vars_created) == (1));

    type_infer_reset(&ctx);

    CHECK((ctx.constraint_count) == (0));
    CHECK((ctx.vars_created) == (0));
    CHECK((ctx.error_count) == (0));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

// ============================================================================
// Type Variable Tests
// ============================================================================

TEST_CASE("fresh_var") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    Type const* v1 = type_infer_fresh_var(&ctx);
    Type const* v2 = type_infer_fresh_var(&ctx);

    CHECK((v1) != (nullptr));
    CHECK((v2) != (nullptr));
    CHECK((v1->kind) == (TYPE_VAR));
    CHECK((v2->kind) == (TYPE_VAR));
    CHECK((v1->as.var.id) != (v2->as.var.id));
    CHECK((ctx.vars_created) == (2));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

TEST_CASE("named_var") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    Type const* v = type_infer_named_var(&ctx, "T");

    CHECK((v) != (nullptr));
    CHECK((v->kind) == (TYPE_VAR));
    CHECK(v->as.var.name != nullptr);
    CHECK(strcmp(v->as.var.name, "T") == 0);

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

// ============================================================================
// Constraint Generation Tests
// ============================================================================

TEST_CASE("constrain_equal") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    Type* int_t = type_int(&types);
    Type* var = type_infer_fresh_var(&ctx);

    type_infer_constrain_equal(&ctx, var, int_t, make_loc(1, 1, 0));

    CHECK((ctx.constraint_count) == (1));
    CHECK((ctx.constraints_generated) == (1));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

TEST_CASE("constrain_arithmetic") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    Type* var = type_infer_fresh_var(&ctx);
    type_infer_constrain_arithmetic(&ctx, var, make_loc(1, 1, 0));

    CHECK((ctx.constraint_count) == (1));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

TEST_CASE("constrain_callable") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    Type* var = type_infer_fresh_var(&ctx);
    type_infer_constrain_callable(&ctx, var, make_loc(1, 1, 0));

    CHECK((ctx.constraint_count) == (1));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

// ============================================================================
// Substitution Tests
// ============================================================================

TEST_CASE("bind_and_lookup") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    Type const* var = type_infer_fresh_var(&ctx);
    Type* int_t = type_int(&types);

    CHECK(type_infer_bind(&ctx, var->as.var.id, int_t));

    Type const* result = type_infer_lookup(&ctx, var->as.var.id);
    CHECK((result) == (int_t));

    // Lookup non-existent
    Type const* none = type_infer_lookup(&ctx, 9999);
    CHECK((none) == (nullptr));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

TEST_CASE("apply_simple") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    Type* var = type_infer_fresh_var(&ctx);
    Type* int_t = type_int(&types);

    type_infer_bind(&ctx, var->as.var.id, int_t);

    Type const* result = type_infer_apply(&ctx, var);
    CHECK((result) == (int_t));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

TEST_CASE("apply_array") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    Type* elem_var = type_infer_fresh_var(&ctx);
    Type* arr_t = type_array(&types, elem_var, -1);

    type_infer_bind(&ctx, elem_var->as.var.id, type_int(&types));

    Type const* result = type_infer_apply(&ctx, arr_t);
    CHECK((result->kind) == (TYPE_ARRAY));
    CHECK((type_array_element(result)->kind) == (TYPE_INT));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

// ============================================================================
// Unification Tests
// ============================================================================

TEST_CASE("unify_same") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    Type* int_t = type_int(&types);

    CHECK(type_infer_unify(&ctx, int_t, int_t, make_loc(1, 1, 0)));
    CHECK_FALSE(type_infer_has_errors(&ctx));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

TEST_CASE("unify_var_to_concrete") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    Type* var = type_infer_fresh_var(&ctx);
    Type* int_t = type_int(&types);

    CHECK(type_infer_unify(&ctx, var, int_t, make_loc(1, 1, 0)));

    Type const* result = type_infer_lookup(&ctx, var->as.var.id);
    CHECK((result) == (int_t));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

TEST_CASE("unify_vars") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    Type* v1 = type_infer_fresh_var(&ctx);
    Type* v2 = type_infer_fresh_var(&ctx);

    CHECK(type_infer_unify(&ctx, v1, v2, make_loc(1, 1, 0)));

    // Now bind v2 and v1 should resolve
    type_infer_bind(&ctx, v2->as.var.id, type_string(&types));

    Type const* result = type_infer_apply(&ctx, v1);
    CHECK((result->kind) == (TYPE_STRING));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

TEST_CASE("task_inference_preserves_result_identity") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);
    Type* variable = type_infer_fresh_var(&ctx);
    Type* generic = vj::semantic::type_task(&types, variable);
    Type* integer = vj::semantic::type_task(&types, type_int(&types));
    CHECK(type_infer_unify(&ctx, generic, integer, make_loc(1, 1, 0)));
    Type* applied = type_infer_apply(&ctx, generic);
    CHECK(type_equal(applied, integer));
    Type* floating = vj::semantic::type_task(&types, type_float(&types));
    CHECK_FALSE(type_infer_unify(&ctx, integer, floating, make_loc(2, 1, 0)));
    Type* parameter = type_infer_fresh_var(&ctx);
    Type* leftParameters[] = {parameter};
    Type* rightParameters[] = {type_string(&types)};
    Type* leftFunction = type_function(&types, leftParameters, 1, type_int(&types), false);
    Type* rightFunction = type_function(&types, rightParameters, 1, type_float(&types), false);
    Type* leftTask = vj::semantic::type_task(&types, leftFunction);
    Type* rightTask = vj::semantic::type_task(&types, rightFunction);
    CHECK_FALSE(type_infer_unify(&ctx, leftTask, rightTask, make_loc(3, 1, 0)));
    Type* fresh = type_infer_fresh_var(&ctx);
    Type* recursive = vj::semantic::type_task(&types, fresh);
    CHECK(type_infer_occurs_check(&ctx, fresh, recursive));
    CHECK_FALSE(type_infer_unify(&ctx, fresh, recursive, make_loc(3, 1, 0)));
    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

TEST_CASE("unify_arrays") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    Type* arr1 = type_array(&types, type_int(&types), -1);
    Type* arr2 = type_array(&types, type_int(&types), -1);

    CHECK(type_infer_unify(&ctx, arr1, arr2, make_loc(1, 1, 0)));
    CHECK_FALSE(type_infer_has_errors(&ctx));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

TEST_CASE("unify_fail_different_types") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    CHECK_FALSE(type_infer_unify(&ctx, type_int(&types), type_string(&types),
                                  make_loc(1, 1, 0)));
    CHECK(type_infer_has_errors(&ctx));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

TEST_CASE("unify_numeric_widening") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    // int and float should unify (numeric widening)
    CHECK(type_infer_unify(&ctx, type_int(&types), type_float(&types),
                           make_loc(1, 1, 0)));
    CHECK_FALSE(type_infer_has_errors(&ctx));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

TEST_CASE("occurs_check") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    Type* var = type_infer_fresh_var(&ctx);
    Type* arr = type_array(&types, var, -1);

    // var = Array<var> should fail (infinite type)
    CHECK_FALSE(type_infer_unify(&ctx, var, arr, make_loc(1, 1, 0)));
    CHECK(type_infer_has_errors(&ctx));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

// ============================================================================
// Constraint Solving Tests
// ============================================================================

TEST_CASE("solve_simple") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    Type* var = type_infer_fresh_var(&ctx);
    type_infer_constrain_equal(&ctx, var, type_int(&types), make_loc(1, 1, 0));

    CHECK(type_infer_solve(&ctx));

    Type const* result = type_infer_apply(&ctx, var);
    CHECK((result->kind) == (TYPE_INT));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

TEST_CASE("solve_chain") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    Type* v1 = type_infer_fresh_var(&ctx);
    Type* v2 = type_infer_fresh_var(&ctx);
    Type* v3 = type_infer_fresh_var(&ctx);

    // v1 = v2, v2 = v3, v3 = int
    type_infer_constrain_equal(&ctx, v1, v2, make_loc(1, 1, 0));
    type_infer_constrain_equal(&ctx, v2, v3, make_loc(1, 5, 4));
    type_infer_constrain_equal(&ctx, v3, type_int(&types), make_loc(1, 9, 8));

    CHECK(type_infer_solve(&ctx));

    CHECK((type_infer_apply(&ctx, v1)->kind) == (TYPE_INT));
    CHECK((type_infer_apply(&ctx, v2)->kind) == (TYPE_INT));
    CHECK((type_infer_apply(&ctx, v3)->kind) == (TYPE_INT));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

TEST_CASE("solve_arithmetic") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    Type* var = type_infer_fresh_var(&ctx);
    type_infer_constrain_arithmetic(&ctx, var, make_loc(1, 1, 0));

    CHECK(type_infer_solve(&ctx));

    // Arithmetic defaults to int
    Type const* result = type_infer_apply(&ctx, var);
    CHECK((result->kind) == (TYPE_INT));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

// ============================================================================
// Expression Inference Tests
// ============================================================================

TEST_CASE("infer_literal") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    ASTExpr const* expr = ast_integer_lit(&arena, 42, make_loc(1, 1, 0));
    Type const* result = type_infer_expr(&ctx, expr);

    CHECK((result->kind) == (TYPE_INT));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

TEST_CASE("infer_binary_arithmetic") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    ASTExpr* left = ast_integer_lit(&arena, 1, make_loc(1, 1, 0));
    ASTExpr* right = ast_integer_lit(&arena, 2, make_loc(1, 5, 4));
    ASTExpr const* add = ast_binary_expr(&arena, left, TOKEN_PLUS, right, make_loc(1, 1, 0));

    Type* result = type_infer_expr(&ctx, add);
    type_infer_solve(&ctx);
    result = type_infer_apply(&ctx, result);

    CHECK((result->kind) == (TYPE_INT));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

TEST_CASE("infer_binary_comparison") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    ASTExpr* left = ast_integer_lit(&arena, 1, make_loc(1, 1, 0));
    ASTExpr* right = ast_integer_lit(&arena, 2, make_loc(1, 5, 4));
    ASTExpr const* cmp = ast_binary_expr(&arena, left, TOKEN_LESS, right, make_loc(1, 1, 0));

    Type const* result = type_infer_expr(&ctx, cmp);
    CHECK((result->kind) == (TYPE_BOOL));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

TEST_CASE("infer_ternary") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    ASTExpr* cond = ast_bool_lit(&arena, true, make_loc(1, 1, 0));
    ASTExpr* then_e = ast_integer_lit(&arena, 1, make_loc(1, 8, 7));
    ASTExpr* else_e = ast_integer_lit(&arena, 2, make_loc(1, 12, 11));
    ASTExpr const* ternary = ast_ternary_expr(&arena, cond, then_e, else_e, make_loc(1, 1, 0));

    Type* result = type_infer_expr(&ctx, ternary);
    type_infer_solve(&ctx);
    result = type_infer_apply(&ctx, result);

    CHECK((result->kind) == (TYPE_INT));
    CHECK_FALSE(type_infer_has_errors(&ctx));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

TEST_CASE("infer_array") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    ASTExpr** elements = static_cast<ASTExpr**>(arena_alloc(&arena, 3 * sizeof(ASTExpr*)));
    elements[0] = ast_integer_lit(&arena, 1, make_loc(1, 2, 1));
    elements[1] = ast_integer_lit(&arena, 2, make_loc(1, 5, 4));
    elements[2] = ast_integer_lit(&arena, 3, make_loc(1, 8, 7));

    ASTExpr const* arr = ast_array_lit(&arena, elements, 3, make_loc(1, 1, 0));

    Type* result = type_infer_expr(&ctx, arr);
    type_infer_solve(&ctx);
    result = type_infer_apply(&ctx, result);

    CHECK((result->kind) == (TYPE_ARRAY));
    CHECK((type_array_element(result)->kind) == (TYPE_INT));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

// ============================================================================
// Parsed Expression Inference Tests
// ============================================================================

TEST_CASE("infer_parsed_arithmetic") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    ASTProgram const* prog = parse_source("1 + 2 * 3", &arena);
    CHECK((prog) != (nullptr));

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    Type* result = type_infer_expr(&ctx, expr);
    type_infer_solve(&ctx);
    result = type_infer_apply(&ctx, result);

    CHECK((result->kind) == (TYPE_INT));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

TEST_CASE("infer_parsed_comparison") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    ASTProgram const* prog = parse_source("1 < 2 && 3 > 0", &arena);
    CHECK((prog) != (nullptr));

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    Type const* result = type_infer_expr(&ctx, expr);

    CHECK((result->kind) == (TYPE_BOOL));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

TEST_CASE("infer_parsed_ternary") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    ASTProgram const* prog = parse_source("true ? 1.5 : 2.5", &arena);
    CHECK((prog) != (nullptr));

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    Type* result = type_infer_expr(&ctx, expr);
    type_infer_solve(&ctx);
    result = type_infer_apply(&ctx, result);

    CHECK((result->kind) == (TYPE_FLOAT));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

TEST_CASE("infer_parsed_array") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    ASTProgram const* prog = parse_source("[\"a\", \"b\", \"c\"]", &arena);
    CHECK((prog) != (nullptr));

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    Type* result = type_infer_expr(&ctx, expr);
    type_infer_solve(&ctx);
    result = type_infer_apply(&ctx, result);

    CHECK((result->kind) == (TYPE_ARRAY));
    CHECK((type_array_element(result)->kind) == (TYPE_STRING));
    CHECK((type_array_size(result)) == (-1));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

TEST_CASE("infer_parsed_empty_array_defaults_to_any") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    ASTProgram const* prog = parse_source("[]", &arena);
    CHECK((prog) != (nullptr));

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    Type* result = type_infer_expr(&ctx, expr);
    type_infer_solve(&ctx);
    result = type_infer_apply(&ctx, result);

    CHECK((result->kind) == (TYPE_ARRAY));
    CHECK((type_array_element(result)->kind) == (TYPE_UNKNOWN));
    CHECK_FALSE(type_infer_has_errors(&ctx));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

TEST_CASE("infer_parsed_heterogeneous_array_uses_union") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    ASTProgram const* prog = parse_source("[\"a\", 7, true]", &arena);
    CHECK((prog) != (nullptr));

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    Type* result = type_infer_expr(&ctx, expr);
    type_infer_solve(&ctx);
    result = type_infer_apply(&ctx, result);

    CHECK((result->kind) == (TYPE_ARRAY));
    CHECK((type_array_element(result)->kind) == (TYPE_UNION));
    CHECK((type_array_size(result)) == (-1));
    CHECK_FALSE(type_infer_has_errors(&ctx));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

// ============================================================================
// Program Inference Tests
// ============================================================================

TEST_CASE("infer_program") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    ASTProgram const* prog = parse_source("let x = 42\nlet y = x + 1", &arena);
    CHECK((prog) != (nullptr));

    CHECK(type_infer_program(&ctx, prog));
    CHECK_FALSE(type_infer_has_errors(&ctx));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

// ============================================================================
// Error Handling Tests
// ============================================================================

TEST_CASE("error_tracking") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    CHECK_FALSE(type_infer_has_errors(&ctx));
    CHECK((type_infer_error_count(&ctx)) == (0));

    type_infer_add_error(&ctx, INFER_ERROR_UNIFICATION, "Test error",
                        make_loc(1, 1, 0), nullptr, nullptr);

    CHECK(type_infer_has_errors(&ctx));
    CHECK((type_infer_error_count(&ctx)) == (1));

    const InferError* err = type_infer_get_error(&ctx, 0);
    CHECK((err) != (nullptr));
    CHECK((err->code) == (INFER_ERROR_UNIFICATION));
    CHECK(strcmp(err->message, "Test error") == 0);

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
}

TEST_CASE("error_messages") {
    CHECK(strcmp(type_infer_error_message(INFER_ERROR_NONE), "No error") == 0);
    CHECK(strcmp(type_infer_error_message(INFER_ERROR_UNIFICATION),
                 "Type unification failed") == 0);
    CHECK(strcmp(type_infer_error_message(INFER_ERROR_OCCURS_CHECK),
                 "Infinite type detected") == 0);
}

// ============================================================================
// Debugging Tests
// ============================================================================

TEST_CASE("constraint_kind_names") {
    CHECK(strcmp(constraint_kind_name(CONSTRAINT_EQUAL), "EQUAL") == 0);
    CHECK(strcmp(constraint_kind_name(CONSTRAINT_COMPATIBLE), "COMPATIBLE") == 0);
    CHECK(strcmp(constraint_kind_name(CONSTRAINT_ARITHMETIC), "ARITHMETIC") == 0);
    CHECK(strcmp(constraint_kind_name(CONSTRAINT_CALLABLE), "CALLABLE") == 0);
}

// ============================================================================
// Main
// ============================================================================


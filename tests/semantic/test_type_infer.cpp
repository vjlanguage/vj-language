/**
 * @file test_type_infer.cpp
 * @brief Unit tests for the type inference framework
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 */

#include "vj/token.hpp"
#include "vj/type_infer.hpp"
#include "vj/arena.hpp"
#include "vj/type.hpp"
#include "vj/type_view.hpp"
using enum TypeKind;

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

// ============================================================================
// Initialization Tests
// ============================================================================

TEST(infer_init) {
    Arena arena;
    arena_init(&arena, 4096);

    TypeContext types;
    type_context_init(&types, &arena);
    vj::TypeContextGuard types_guard(&types);

    TypeInferContext ctx;
    ASSERT_TRUE(type_infer_init(&ctx, &types, &arena));
    ASSERT_EQ(ctx.constraint_count, 0);
    ASSERT_EQ(ctx.error_count, 0);
    ASSERT_FALSE(type_infer_has_errors(&ctx));

    type_infer_destroy(&ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(infer_init_null) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);

    TypeInferContext ctx;
    ASSERT_FALSE(type_infer_init(nullptr, &types, &arena));
    ASSERT_FALSE(type_infer_init(&ctx, nullptr, &arena));
    ASSERT_FALSE(type_infer_init(&ctx, &types, nullptr));

    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(infer_reset) {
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

    ASSERT_EQ(ctx.constraint_count, 1);
    ASSERT_EQ(ctx.vars_created, 1);

    type_infer_reset(&ctx);

    ASSERT_EQ(ctx.constraint_count, 0);
    ASSERT_EQ(ctx.vars_created, 0);
    ASSERT_EQ(ctx.error_count, 0);

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Type Variable Tests
// ============================================================================

TEST(fresh_var) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    Type const* v1 = type_infer_fresh_var(&ctx);
    Type const* v2 = type_infer_fresh_var(&ctx);

    ASSERT_NE(v1, nullptr);
    ASSERT_NE(v2, nullptr);
    ASSERT_EQ(v1->kind, TYPE_VAR);
    ASSERT_EQ(v2->kind, TYPE_VAR);
    ASSERT_NE(v1->as.var.id, v2->as.var.id);
    ASSERT_EQ(ctx.vars_created, 2);

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(named_var) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    Type const* v = type_infer_named_var(&ctx, "T");

    ASSERT_NE(v, nullptr);
    ASSERT_EQ(v->kind, TYPE_VAR);
    ASSERT(v->as.var.name != nullptr);
    ASSERT(strcmp(v->as.var.name, "T") == 0);

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Constraint Generation Tests
// ============================================================================

TEST(constrain_equal) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    Type* int_t = type_int(&types);
    Type* var = type_infer_fresh_var(&ctx);

    type_infer_constrain_equal(&ctx, var, int_t, make_loc(1, 1, 0));

    ASSERT_EQ(ctx.constraint_count, 1);
    ASSERT_EQ(ctx.constraints_generated, 1);

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(constrain_arithmetic) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    Type* var = type_infer_fresh_var(&ctx);
    type_infer_constrain_arithmetic(&ctx, var, make_loc(1, 1, 0));

    ASSERT_EQ(ctx.constraint_count, 1);

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(constrain_callable) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    Type* var = type_infer_fresh_var(&ctx);
    type_infer_constrain_callable(&ctx, var, make_loc(1, 1, 0));

    ASSERT_EQ(ctx.constraint_count, 1);

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Substitution Tests
// ============================================================================

TEST(bind_and_lookup) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    Type const* var = type_infer_fresh_var(&ctx);
    Type* int_t = type_int(&types);

    ASSERT_TRUE(type_infer_bind(&ctx, var->as.var.id, int_t));

    Type const* result = type_infer_lookup(&ctx, var->as.var.id);
    ASSERT_EQ(result, int_t);

    // Lookup non-existent
    Type const* none = type_infer_lookup(&ctx, 9999);
    ASSERT_EQ(none, nullptr);

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(apply_simple) {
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
    ASSERT_EQ(result, int_t);

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(apply_array) {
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
    ASSERT_EQ(result->kind, TYPE_ARRAY);
    ASSERT_EQ(type_array_element(result)->kind, TYPE_INT);

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Unification Tests
// ============================================================================

TEST(unify_same) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    Type* int_t = type_int(&types);

    ASSERT_TRUE(type_infer_unify(&ctx, int_t, int_t, make_loc(1, 1, 0)));
    ASSERT_FALSE(type_infer_has_errors(&ctx));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(unify_var_to_concrete) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    Type* var = type_infer_fresh_var(&ctx);
    Type* int_t = type_int(&types);

    ASSERT_TRUE(type_infer_unify(&ctx, var, int_t, make_loc(1, 1, 0)));

    Type const* result = type_infer_lookup(&ctx, var->as.var.id);
    ASSERT_EQ(result, int_t);

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(unify_vars) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    Type* v1 = type_infer_fresh_var(&ctx);
    Type* v2 = type_infer_fresh_var(&ctx);

    ASSERT_TRUE(type_infer_unify(&ctx, v1, v2, make_loc(1, 1, 0)));

    // Now bind v2 and v1 should resolve
    type_infer_bind(&ctx, v2->as.var.id, type_string(&types));

    Type const* result = type_infer_apply(&ctx, v1);
    ASSERT_EQ(result->kind, TYPE_STRING);

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(task_inference_preserves_result_identity) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);
    Type* variable = type_infer_fresh_var(&ctx);
    Type* generic = vj::semantic::type_task(&types, variable);
    Type* integer = vj::semantic::type_task(&types, type_int(&types));
    ASSERT_TRUE(type_infer_unify(&ctx, generic, integer, make_loc(1, 1, 0)));
    Type* applied = type_infer_apply(&ctx, generic);
    ASSERT_TRUE(type_equal(applied, integer));
    Type* floating = vj::semantic::type_task(&types, type_float(&types));
    ASSERT_FALSE(type_infer_unify(&ctx, integer, floating, make_loc(2, 1, 0)));
    Type* parameter = type_infer_fresh_var(&ctx);
    Type* leftParameters[] = {parameter};
    Type* rightParameters[] = {type_string(&types)};
    Type* leftFunction = type_function(&types, leftParameters, 1, type_int(&types), false);
    Type* rightFunction = type_function(&types, rightParameters, 1, type_float(&types), false);
    Type* leftTask = vj::semantic::type_task(&types, leftFunction);
    Type* rightTask = vj::semantic::type_task(&types, rightFunction);
    ASSERT_FALSE(type_infer_unify(&ctx, leftTask, rightTask, make_loc(3, 1, 0)));
    Type* fresh = type_infer_fresh_var(&ctx);
    Type* recursive = vj::semantic::type_task(&types, fresh);
    ASSERT_TRUE(type_infer_occurs_check(&ctx, fresh, recursive));
    ASSERT_FALSE(type_infer_unify(&ctx, fresh, recursive, make_loc(3, 1, 0)));
    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(unify_arrays) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    Type* arr1 = type_array(&types, type_int(&types), -1);
    Type* arr2 = type_array(&types, type_int(&types), -1);

    ASSERT_TRUE(type_infer_unify(&ctx, arr1, arr2, make_loc(1, 1, 0)));
    ASSERT_FALSE(type_infer_has_errors(&ctx));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(unify_fail_different_types) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    ASSERT_FALSE(type_infer_unify(&ctx, type_int(&types), type_string(&types),
                                  make_loc(1, 1, 0)));
    ASSERT_TRUE(type_infer_has_errors(&ctx));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(unify_numeric_widening) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    // int and float should unify (numeric widening)
    ASSERT_TRUE(type_infer_unify(&ctx, type_int(&types), type_float(&types),
                                make_loc(1, 1, 0)));
    ASSERT_FALSE(type_infer_has_errors(&ctx));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(occurs_check) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    Type* var = type_infer_fresh_var(&ctx);
    Type* arr = type_array(&types, var, -1);

    // var = Array<var> should fail (infinite type)
    ASSERT_FALSE(type_infer_unify(&ctx, var, arr, make_loc(1, 1, 0)));
    ASSERT_TRUE(type_infer_has_errors(&ctx));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Constraint Solving Tests
// ============================================================================

TEST(solve_simple) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    Type* var = type_infer_fresh_var(&ctx);
    type_infer_constrain_equal(&ctx, var, type_int(&types), make_loc(1, 1, 0));

    ASSERT_TRUE(type_infer_solve(&ctx));

    Type const* result = type_infer_apply(&ctx, var);
    ASSERT_EQ(result->kind, TYPE_INT);

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(solve_chain) {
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

    ASSERT_TRUE(type_infer_solve(&ctx));

    ASSERT_EQ(type_infer_apply(&ctx, v1)->kind, TYPE_INT);
    ASSERT_EQ(type_infer_apply(&ctx, v2)->kind, TYPE_INT);
    ASSERT_EQ(type_infer_apply(&ctx, v3)->kind, TYPE_INT);

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(solve_arithmetic) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    Type* var = type_infer_fresh_var(&ctx);
    type_infer_constrain_arithmetic(&ctx, var, make_loc(1, 1, 0));

    ASSERT_TRUE(type_infer_solve(&ctx));

    // Arithmetic defaults to int
    Type const* result = type_infer_apply(&ctx, var);
    ASSERT_EQ(result->kind, TYPE_INT);

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Expression Inference Tests
// ============================================================================

TEST(infer_literal) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    ASTExpr const* expr = ast_integer_lit(&arena, 42, make_loc(1, 1, 0));
    Type const* result = type_infer_expr(&ctx, expr);

    ASSERT_EQ(result->kind, TYPE_INT);

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(infer_binary_arithmetic) {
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

    ASSERT_EQ(result->kind, TYPE_INT);

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(infer_binary_comparison) {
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
    ASSERT_EQ(result->kind, TYPE_BOOL);

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(infer_ternary) {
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

    ASSERT_EQ(result->kind, TYPE_INT);
    ASSERT_FALSE(type_infer_has_errors(&ctx));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(infer_array) {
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

    ASSERT_EQ(result->kind, TYPE_ARRAY);
    ASSERT_EQ(type_array_element(result)->kind, TYPE_INT);

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Parsed Expression Inference Tests
// ============================================================================

TEST(infer_parsed_arithmetic) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    ASTProgram const* prog = parse_source("1 + 2 * 3", &arena);
    ASSERT_NE(prog, nullptr);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    Type* result = type_infer_expr(&ctx, expr);
    type_infer_solve(&ctx);
    result = type_infer_apply(&ctx, result);

    ASSERT_EQ(result->kind, TYPE_INT);

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(infer_parsed_comparison) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    ASTProgram const* prog = parse_source("1 < 2 && 3 > 0", &arena);
    ASSERT_NE(prog, nullptr);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    Type const* result = type_infer_expr(&ctx, expr);

    ASSERT_EQ(result->kind, TYPE_BOOL);

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(infer_parsed_ternary) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    ASTProgram const* prog = parse_source("true ? 1.5 : 2.5", &arena);
    ASSERT_NE(prog, nullptr);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    Type* result = type_infer_expr(&ctx, expr);
    type_infer_solve(&ctx);
    result = type_infer_apply(&ctx, result);

    ASSERT_EQ(result->kind, TYPE_FLOAT);

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(infer_parsed_array) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    ASTProgram const* prog = parse_source("[\"a\", \"b\", \"c\"]", &arena);
    ASSERT_NE(prog, nullptr);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    Type* result = type_infer_expr(&ctx, expr);
    type_infer_solve(&ctx);
    result = type_infer_apply(&ctx, result);

    ASSERT_EQ(result->kind, TYPE_ARRAY);
    ASSERT_EQ(type_array_element(result)->kind, TYPE_STRING);
    ASSERT_EQ(type_array_size(result), -1);

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(infer_parsed_empty_array_defaults_to_any) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    ASTProgram const* prog = parse_source("[]", &arena);
    ASSERT_NE(prog, nullptr);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    Type* result = type_infer_expr(&ctx, expr);
    type_infer_solve(&ctx);
    result = type_infer_apply(&ctx, result);

    ASSERT_EQ(result->kind, TYPE_ARRAY);
    ASSERT_EQ(type_array_element(result)->kind, TYPE_UNKNOWN);
    ASSERT_FALSE(type_infer_has_errors(&ctx));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(infer_parsed_heterogeneous_array_uses_union) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    ASTProgram const* prog = parse_source("[\"a\", 7, true]", &arena);
    ASSERT_NE(prog, nullptr);

    ASTExpr const* expr = prog->statements[0]->as.expression.expr;
    Type* result = type_infer_expr(&ctx, expr);
    type_infer_solve(&ctx);
    result = type_infer_apply(&ctx, result);

    ASSERT_EQ(result->kind, TYPE_ARRAY);
    ASSERT_EQ(type_array_element(result)->kind, TYPE_UNION);
    ASSERT_EQ(type_array_size(result), -1);
    ASSERT_FALSE(type_infer_has_errors(&ctx));

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Program Inference Tests
// ============================================================================

TEST(infer_program) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    ASTProgram const* prog = parse_source("let x = 42\nlet y = x + 1", &arena);
    ASSERT_NE(prog, nullptr);

    ASSERT_TRUE(type_infer_program(&ctx, prog));
    ASSERT_FALSE(type_infer_has_errors(&ctx));

    type_infer_destroy(&ctx);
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
    TypeInferContext ctx;
    type_infer_init(&ctx, &types, &arena);

    ASSERT_FALSE(type_infer_has_errors(&ctx));
    ASSERT_EQ(type_infer_error_count(&ctx), 0);

    type_infer_add_error(&ctx, INFER_ERROR_UNIFICATION, "Test error",
                        make_loc(1, 1, 0), nullptr, nullptr);

    ASSERT_TRUE(type_infer_has_errors(&ctx));
    ASSERT_EQ(type_infer_error_count(&ctx), 1);

    const InferError* err = type_infer_get_error(&ctx, 0);
    ASSERT_NE(err, nullptr);
    ASSERT_EQ(err->code, INFER_ERROR_UNIFICATION);
    ASSERT(strcmp(err->message, "Test error") == 0);

    type_infer_destroy(&ctx);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(error_messages) {
    ASSERT(strcmp(type_infer_error_message(INFER_ERROR_NONE), "No error") == 0);
    ASSERT(strcmp(type_infer_error_message(INFER_ERROR_UNIFICATION),
                 "Type unification failed") == 0);
    ASSERT(strcmp(type_infer_error_message(INFER_ERROR_OCCURS_CHECK),
                 "Infinite type detected") == 0);
    return true;
}

// ============================================================================
// Debugging Tests
// ============================================================================

TEST(constraint_kind_names) {
    ASSERT(strcmp(constraint_kind_name(CONSTRAINT_EQUAL), "EQUAL") == 0);
    ASSERT(strcmp(constraint_kind_name(CONSTRAINT_COMPATIBLE), "COMPATIBLE") == 0);
    ASSERT(strcmp(constraint_kind_name(CONSTRAINT_ARITHMETIC), "ARITHMETIC") == 0);
    ASSERT(strcmp(constraint_kind_name(CONSTRAINT_CALLABLE), "CALLABLE") == 0);
    return true;
}

// ============================================================================
// Main
// ============================================================================

static void run_infer_initialization_tests(void) {
    printf("Initialization Tests:\n");
    RUN_TEST(infer_init);
    RUN_TEST(infer_init_null);
    RUN_TEST(infer_reset);
}

static void run_infer_constraint_tests(void) {
    printf("\nType Variable Tests:\n");
    RUN_TEST(fresh_var);
    RUN_TEST(named_var);

    printf("\nConstraint Generation Tests:\n");
    RUN_TEST(constrain_equal);
    RUN_TEST(constrain_arithmetic);
    RUN_TEST(constrain_callable);
}

static void run_infer_unification_tests(void) {
    printf("\nSubstitution Tests:\n");
    RUN_TEST(bind_and_lookup);
    RUN_TEST(apply_simple);
    RUN_TEST(apply_array);

    printf("\nUnification Tests:\n");
    RUN_TEST(unify_same);
    RUN_TEST(unify_var_to_concrete);
    RUN_TEST(unify_vars);
    RUN_TEST(unify_arrays);
    RUN_TEST(task_inference_preserves_result_identity);
    RUN_TEST(unify_fail_different_types);
    RUN_TEST(unify_numeric_widening);
    RUN_TEST(occurs_check);
}

static void run_infer_solving_tests(void) {
    printf("\nConstraint Solving Tests:\n");
    RUN_TEST(solve_simple);
    RUN_TEST(solve_chain);
    RUN_TEST(solve_arithmetic);

    printf("\nExpression Inference Tests:\n");
    RUN_TEST(infer_literal);
    RUN_TEST(infer_binary_arithmetic);
    RUN_TEST(infer_binary_comparison);
    RUN_TEST(infer_ternary);
    RUN_TEST(infer_array);

}

static void run_infer_parsed_expression_tests(void) {
    printf("\nParsed Expression Inference Tests:\n");
    RUN_TEST(infer_parsed_arithmetic);
    RUN_TEST(infer_parsed_comparison);
    RUN_TEST(infer_parsed_ternary);
    RUN_TEST(infer_parsed_array);
    RUN_TEST(infer_parsed_empty_array_defaults_to_any);
    RUN_TEST(infer_parsed_heterogeneous_array_uses_union);
}

static void run_infer_program_and_diagnostics_tests(void) {
    printf("\nProgram Inference Tests:\n");
    RUN_TEST(infer_program);

    printf("\nError Handling Tests:\n");
    RUN_TEST(error_tracking);
    RUN_TEST(error_messages);

    printf("\nDebugging Tests:\n");
    RUN_TEST(constraint_kind_names);
}

int main(void) {
    printf("Running Type Inference Tests\n");
    printf("============================\n\n");

    run_infer_initialization_tests();
    run_infer_constraint_tests();
    run_infer_unification_tests();
    run_infer_solving_tests();
    run_infer_parsed_expression_tests();
    run_infer_program_and_diagnostics_tests();

    printf("\n============================\n");
    printf("Tests passed: %d\n", tests_passed);
    printf("Tests failed: %d\n", tests_failed);
    printf("Total: %d\n", tests_passed + tests_failed);

    return tests_failed > 0 ? 1 : 0;
}
#include "vj/ast.hpp"

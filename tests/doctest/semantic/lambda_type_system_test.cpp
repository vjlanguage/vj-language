/**
 * @file testLambda_type_system.cpp
 * @brief Tests for Lambda Type System Features
 */

#include "doctest/doctest.h"
#include <cstdio>
// Assertions are the test oracle and must execute initialization in every profile.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cstring>
#include "vj/arena.hpp"
#include "vj/type.hpp"
using enum TypeKind;
using enum TypeFlags;



// ============================================================================
// Test: Function Type Creation
// ============================================================================

TEST_CASE("lambda_type_function_type_creation") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    REQUIRE(arena != nullptr);
    
    TypeContext ctx;
    REQUIRE(type_context_init(&ctx, arena));
    
    // Create function type: (int, int) -> int
    Type* params[2] = {ctx.type_int, ctx.type_int};
    Type const* func = type_function(&ctx, params, 2, ctx.type_int, false);

    REQUIRE(func != nullptr);
    REQUIRE(func->kind == TYPE_FUNCTION);
    REQUIRE(type_function_param_count(func) == 2);
    REQUIRE(type_function_return(func) == ctx.type_int);
    REQUIRE(type_function_param(func, 0) == ctx.type_int);
    REQUIRE(type_function_param(func, 1) == ctx.type_int);
    REQUIRE(!type_function_is_variadic(func));
    
    type_context_destroy(&ctx);
    arena_destroy(arena);
}

// ============================================================================
// Test: Function Type Compatibility
// ============================================================================

TEST_CASE("lambda_type_function_type_compatibility_exact") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    TypeContext ctx;
    type_context_init(&ctx, arena);
    
    // (int, int) -> int
    Type* params1[2] = {ctx.type_int, ctx.type_int};
    Type const* func1 = type_function(&ctx, params1, 2, ctx.type_int, false);

    // (int, int) -> int (same)
    Type* params2[2] = {ctx.type_int, ctx.type_int};
    Type const* func2 = type_function(&ctx, params2, 2, ctx.type_int, false);

    // Should be compatible
    REQUIRE(type_function_compatible(func1, func2));
    REQUIRE(type_function_compatible(func2, func1));
    
    type_context_destroy(&ctx);
    arena_destroy(arena);
}

TEST_CASE("lambda_type_function_type_compatibility_different_params") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    TypeContext ctx;
    type_context_init(&ctx, arena);
    
    // (int, int) -> int
    Type* params1[2] = {ctx.type_int, ctx.type_int};
    Type const* func1 = type_function(&ctx, params1, 2, ctx.type_int, false);

    // (int, float) -> int (different params)
    Type* params2[2] = {ctx.type_int, ctx.type_float};
    Type const* func2 = type_function(&ctx, params2, 2, ctx.type_int, false);

    // Should not be compatible
    REQUIRE(!type_function_compatible(func1, func2));
    
    type_context_destroy(&ctx);
    arena_destroy(arena);
}

TEST_CASE("lambda_type_function_type_compatibility_different_return") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    TypeContext ctx;
    type_context_init(&ctx, arena);
    
    // (int, int) -> int
    Type* params1[2] = {ctx.type_int, ctx.type_int};
    Type const* func1 = type_function(&ctx, params1, 2, ctx.type_int, false);

    // (int, int) -> float (different return)
    Type* params2[2] = {ctx.type_int, ctx.type_int};
    Type const* func2 = type_function(&ctx, params2, 2, ctx.type_float, false);

    // Should not be compatible
    REQUIRE(!type_function_compatible(func1, func2));
    
    type_context_destroy(&ctx);
    arena_destroy(arena);
}

TEST_CASE("lambda_type_function_type_compatibility_param_count") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    TypeContext ctx;
    type_context_init(&ctx, arena);
    
    // (int, int) -> int
    Type* params1[2] = {ctx.type_int, ctx.type_int};
    Type const* func1 = type_function(&ctx, params1, 2, ctx.type_int, false);

    // (int) -> int (different param count)
    Type* params2[1] = {ctx.type_int};
    Type const* func2 = type_function(&ctx, params2, 1, ctx.type_int, false);

    // Should not be compatible
    REQUIRE(!type_function_compatible(func1, func2));
    
    type_context_destroy(&ctx);
    arena_destroy(arena);
}

// ============================================================================
// Test: Function Signature Matching
// ============================================================================

TEST_CASE("lambda_type_function_matches_signature") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    TypeContext ctx;
    type_context_init(&ctx, arena);
    
    // (int, float) -> string
    Type* params[2] = {ctx.type_int, ctx.type_float};
    Type const* func = type_function(&ctx, params, 2, ctx.type_string, false);

    // Check if matches (int, float) -> string
    Type* check_params[2] = {ctx.type_int, ctx.type_float};
    REQUIRE(type_function_matches_signature(func, check_params, 2, ctx.type_string));
    
    // Check with wrong return type
    REQUIRE(!type_function_matches_signature(func, check_params, 2, ctx.type_int));
    
    // Check with wrong param types
    Type* wrong_params[2] = {ctx.type_float, ctx.type_int};
    REQUIRE(!type_function_matches_signature(func, wrong_params, 2, ctx.type_string));
    
    // Check with wrong param count
    REQUIRE(!type_function_matches_signature(func, check_params, 1, ctx.type_string));
    
    type_context_destroy(&ctx);
    arena_destroy(arena);
}

// ============================================================================
// Test: Generic Function Types
// ============================================================================

TEST_CASE("lambda_type_generic_function_type") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    TypeContext ctx;
    type_context_init(&ctx, arena);
    
    // Create type parameter T
    TypeParam type_param;
    type_param.name = "T";
    type_param.name_length = 1;
    type_param.constraint = nullptr;
    type_param.default_type = nullptr;
    
    // Create type variable for T
    Type* t_var = type_var_new(&ctx, "T");
    
    // Create generic function: <T>(T, T) -> T
    Type* params[2] = {t_var, t_var};
    Type const* func = type_function_generic(&ctx, &type_param, 1, params, 2, t_var, false);

    REQUIRE(func != nullptr);
    REQUIRE(func->kind == TYPE_FUNCTION);
    bool const is_generic = (func->flags & TYPE_FLAG_GENERIC) != 0;
    REQUIRE(is_generic);
    REQUIRE(func->as.function.type_param_count == 1);
    REQUIRE(func->as.function.type_params != nullptr);
    REQUIRE(strcmp(func->as.function.type_params[0].name, "T") == 0);
    
    type_context_destroy(&ctx);
    arena_destroy(arena);
}

TEST_CASE("lambda_type_generic_function_no_params") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    TypeContext ctx;
    type_context_init(&ctx, arena);
    
    // Non-generic function should not have TYPE_FLAG_GENERIC
    Type* params[1] = {ctx.type_int};
    Type const* func = type_function_generic(&ctx, nullptr, 0, params, 1, ctx.type_int, false);

    REQUIRE(func != nullptr);
    bool const is_generic = (func->flags & TYPE_FLAG_GENERIC) != 0;
    REQUIRE_FALSE(is_generic);
    REQUIRE(func->as.function.type_param_count == 0);
    REQUIRE(func->as.function.type_params == nullptr);
    
    type_context_destroy(&ctx);
    arena_destroy(arena);
}

// ============================================================================
// Test: Higher-Order Function Types
// ============================================================================

TEST_CASE("lambda_type_higher_order_function") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    TypeContext ctx;
    type_context_init(&ctx, arena);
    
    // Create (int) -> int
    Type* inner_params[1] = {ctx.type_int};
    Type* inner_func = type_function(&ctx, inner_params, 1, ctx.type_int, false);
    
    // Create ((int) -> int, int) -> int
    // Takes a function and an int, returns an int
    Type* outer_params[2] = {inner_func, ctx.type_int};
    Type const* outer_func = type_function(&ctx, outer_params, 2, ctx.type_int, false);

    REQUIRE(outer_func != nullptr);
    REQUIRE(type_function_param_count(outer_func) == 2);
    
    // First param should be function type
    Type const* first_param = type_function_param(outer_func, 0);
    REQUIRE(first_param->kind == TYPE_FUNCTION);
    REQUIRE(type_function_param_count(first_param) == 1);
    
    type_context_destroy(&ctx);
    arena_destroy(arena);
}

TEST_CASE("lambda_type_function_returning_function") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    TypeContext ctx;
    type_context_init(&ctx, arena);
    
    // Create (int) -> int
    Type* inner_params[1] = {ctx.type_int};
    Type* inner_func = type_function(&ctx, inner_params, 1, ctx.type_int, false);
    
    // Create (int) -> ((int) -> int)
    // Takes an int, returns a function
    Type* outer_params[1] = {ctx.type_int};
    Type const* outer_func = type_function(&ctx, outer_params, 1, inner_func, false);

    REQUIRE(outer_func != nullptr);
    
    // Return type should be function
    Type const* ret_type = type_function_return(outer_func);
    REQUIRE(ret_type->kind == TYPE_FUNCTION);
    REQUIRE(type_function_param_count(ret_type) == 1);
    REQUIRE(type_function_return(ret_type) == ctx.type_int);
    
    type_context_destroy(&ctx);
    arena_destroy(arena);
}

// ============================================================================
// Test: Variadic Function Types
// ============================================================================

TEST_CASE("lambda_type_variadic_function_type") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    TypeContext ctx;
    type_context_init(&ctx, arena);
    
    // (int, ...) -> void
    Type* params[1] = {ctx.type_int};
    Type const* func = type_function(&ctx, params, 1, ctx.type_void, true);

    REQUIRE(func != nullptr);
    REQUIRE(type_function_is_variadic(func));
    
    type_context_destroy(&ctx);
    arena_destroy(arena);
}

// ============================================================================
// Main
// ============================================================================


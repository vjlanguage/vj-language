/**
 * @file test_type_guard.cpp
 * @brief Unit tests for type guard system
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 */

#include <doctest/doctest.h>

#include "vj/type_guard.hpp"
#include "vj/type.hpp"
using enum TypeKind;
using enum TypeFlags;
#include "vj/arena.hpp"


#include <cstdio>
#include <cstring>


TEST_CASE("context_init") {
    Arena arena;
    arena_init(&arena, 4096);
    
    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);
    
    TypeGuardContext ctx;
    CHECK(type_guard_context_init(&ctx, &arena, &type_ctx));
    
    REQUIRE(ctx.arena);
    REQUIRE(ctx.types);
    CHECK_FALSE(ctx.narrowings);
    CHECK((ctx.current_depth) == (0));
    
    type_guard_context_destroy(&ctx);
    type_context_destroy(&type_ctx);
    arena_destroy_contents(&arena);
}

TEST_CASE("context_init_null") {
    Arena arena;
    arena_init(&arena, 4096);
    
    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);
    
    CHECK_FALSE(type_guard_context_init(nullptr, &arena, &type_ctx));
    
    TypeGuardContext ctx;
    CHECK_FALSE(type_guard_context_init(&ctx, nullptr, &type_ctx));
    CHECK_FALSE(type_guard_context_init(&ctx, &arena, nullptr));
    
    type_context_destroy(&type_ctx);
    arena_destroy_contents(&arena);
}

// ============================================================================
// Scope Management Tests
// ============================================================================

TEST_CASE("scope_enter_exit") {
    Arena arena;
    arena_init(&arena, 4096);
    
    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);
    
    TypeGuardContext ctx;
    type_guard_context_init(&ctx, &arena, &type_ctx);
    
    CHECK((ctx.current_depth) == (0));
    
    type_guard_enter_scope(&ctx);
    CHECK((ctx.current_depth) == (1));
    
    type_guard_enter_scope(&ctx);
    CHECK((ctx.current_depth) == (2));
    
    type_guard_exit_scope(&ctx);
    CHECK((ctx.current_depth) == (1));
    
    type_guard_exit_scope(&ctx);
    CHECK((ctx.current_depth) == (0));
    
    type_guard_context_destroy(&ctx);
    type_context_destroy(&type_ctx);
    arena_destroy_contents(&arena);
}

TEST_CASE("scope_narrowing_cleanup") {
    Arena arena;
    arena_init(&arena, 4096);
    
    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);
    
    TypeGuardContext ctx;
    type_guard_context_init(&ctx, &arena, &type_ctx);
    
    // Create a mock type guard
    TypeGuard guard = {};
    guard.kind = GUARD_TYPEOF;
    guard.var_name = "x";
    guard.var_name_len = 1;
    guard.narrowed_type = type_int(&type_ctx);
    
    // Enter scope and apply guard
    type_guard_enter_scope(&ctx);
    type_guard_apply(&ctx, &guard);
    
    // Narrowing should be found
    Type const* narrowed = type_guard_lookup_narrowed(&ctx, "x", 1);
    REQUIRE(narrowed);
    CHECK((narrowed->kind) == (TYPE_INT));
    
    // Exit scope - narrowing should be removed
    type_guard_exit_scope(&ctx);
    narrowed = type_guard_lookup_narrowed(&ctx, "x", 1);
    CHECK_FALSE(narrowed);
    
    type_guard_context_destroy(&ctx);
    type_context_destroy(&type_ctx);
    arena_destroy_contents(&arena);
}

// ============================================================================
// Type Narrowing Operations Tests
// ============================================================================

TEST_CASE("apply_guard") {
    Arena arena;
    arena_init(&arena, 4096);
    
    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);
    
    TypeGuardContext ctx;
    type_guard_context_init(&ctx, &arena, &type_ctx);
    
    TypeGuard guard = {};
    guard.kind = GUARD_TYPEOF;
    guard.var_name = "value";
    guard.var_name_len = 5;
    guard.narrowed_type = type_string(&type_ctx);
    guard.original_type = type_any(&type_ctx);
    
    type_guard_enter_scope(&ctx);
    type_guard_apply(&ctx, &guard);
    
    CHECK((ctx.narrowings_applied) == (1));

    Type const* narrowed = type_guard_lookup_narrowed(&ctx, "value", 5);
    REQUIRE(narrowed);
    CHECK((narrowed->kind) == (TYPE_STRING));
    
    type_guard_context_destroy(&ctx);
    type_context_destroy(&type_ctx);
    arena_destroy_contents(&arena);
}

TEST_CASE("lookup_narrowed_not_found") {
    Arena arena;
    arena_init(&arena, 4096);
    
    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);
    
    TypeGuardContext ctx;
    type_guard_context_init(&ctx, &arena, &type_ctx);

    Type const* result = type_guard_lookup_narrowed(&ctx, "nonexistent", 11);
    CHECK_FALSE(result);
    
    type_guard_context_destroy(&ctx);
    type_context_destroy(&type_ctx);
    arena_destroy_contents(&arena);
}

TEST_CASE("remove_narrowing") {
    Arena arena;
    arena_init(&arena, 4096);
    
    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);
    
    TypeGuardContext ctx;
    type_guard_context_init(&ctx, &arena, &type_ctx);
    
    TypeGuard guard = {};
    guard.kind = GUARD_TYPEOF;
    guard.var_name = "x";
    guard.var_name_len = 1;
    guard.narrowed_type = type_int(&type_ctx);
    
    type_guard_enter_scope(&ctx);
    type_guard_apply(&ctx, &guard);
    
    // Verify it's there
    REQUIRE(type_guard_lookup_narrowed(&ctx, "x", 1));
    
    // Remove it
    type_guard_remove_narrowing(&ctx, "x", 1);
    
    // Should be gone
    CHECK_FALSE(type_guard_lookup_narrowed(&ctx, "x", 1));
    
    type_guard_context_destroy(&ctx);
    type_context_destroy(&type_ctx);
    arena_destroy_contents(&arena);
}

// ============================================================================
// Type Operations Tests
// ============================================================================

TEST_CASE("type_narrow_exclude") {
    Arena arena;
    arena_init(&arena, 4096);
    
    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);
    
    // Create union: int | string | float
    Type* variants[3];
    variants[0] = type_int(&type_ctx);
    variants[1] = type_string(&type_ctx);
    variants[2] = type_float(&type_ctx);
    
    Type* union_type = type_union(&type_ctx, variants, 3, nullptr, 0);
    REQUIRE(union_type);
    CHECK((union_type->kind) == (TYPE_UNION));
    
    // Exclude string -> should get int | float
    Type const* narrowed =
        type_narrow_exclude(&type_ctx, union_type, type_string(&type_ctx), &arena);
    REQUIRE(narrowed);
    CHECK((narrowed->kind) == (TYPE_UNION));
    CHECK((narrowed->as.union_type.variant_count) == (2));
    
    type_context_destroy(&type_ctx);
    arena_destroy_contents(&arena);
}

TEST_CASE("type_narrow_exclude_single") {
    Arena arena;
    arena_init(&arena, 4096);
    
    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);
    
    // Create union: int | string
    Type* variants[2];
    variants[0] = type_int(&type_ctx);
    variants[1] = type_string(&type_ctx);
    
    Type* union_type = type_union(&type_ctx, variants, 2, nullptr, 0);
    
    // Exclude string -> should get just int
    Type const* narrowed =
        type_narrow_exclude(&type_ctx, union_type, type_string(&type_ctx), &arena);
    REQUIRE(narrowed);
    CHECK((narrowed->kind) == (TYPE_INT));  // Single type, not union
    
    type_context_destroy(&type_ctx);
    arena_destroy_contents(&arena);
}

TEST_CASE("type_narrow_include") {
    Arena arena;
    arena_init(&arena, 4096);
    
    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);
    
    // Create union: int | string
    Type* variants[2];
    variants[0] = type_int(&type_ctx);
    variants[1] = type_string(&type_ctx);
    
    Type* union_type = type_union(&type_ctx, variants, 2, nullptr, 0);
    
    // Include int -> should get int
    Type const* narrowed = type_narrow_include(union_type, type_int(&type_ctx));
    REQUIRE(narrowed);
    CHECK((narrowed->kind) == (TYPE_INT));
    
    // Try to include float (not in union) -> should fail
    narrowed = type_narrow_include(union_type, type_float(&type_ctx));
    CHECK_FALSE(narrowed);
    
    type_context_destroy(&type_ctx);
    arena_destroy_contents(&arena);
}

TEST_CASE("type_remove_null") {
    Arena arena;
    arena_init(&arena, 4096);
    
    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);
    
    // Create nullable type
    Type* nullable = type_nullable(&type_ctx, type_int(&type_ctx));
    REQUIRE(nullable);
    CHECK((nullable->flags & TYPE_FLAG_NULLABLE) != 0);
    
    // Remove null
    Type const* non_null = type_remove_null(&type_ctx, nullable, &arena);
    REQUIRE(non_null);
    CHECK((non_null->flags & TYPE_FLAG_NULLABLE) == 0);
    
    type_context_destroy(&type_ctx);
    arena_destroy_contents(&arena);
}

TEST_CASE("type_is_narrowable") {
    Arena arena;
    arena_init(&arena, 4096);
    
    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);
    
    // Union types are narrowable
    Type* variants[2];
    variants[0] = type_int(&type_ctx);
    variants[1] = type_string(&type_ctx);
    Type* union_type = type_union(&type_ctx, variants, 2, nullptr, 0);
    CHECK(type_is_narrowable(union_type));
    
    // Nullable types are narrowable
    Type* nullable = type_nullable(&type_ctx, type_int(&type_ctx));
    CHECK(type_is_narrowable(nullable));
    
    // Any is narrowable
    CHECK(type_is_narrowable(type_any(&type_ctx)));
    
    // Primitive int is not narrowable
    CHECK_FALSE(type_is_narrowable(type_int(&type_ctx)));
    
    type_context_destroy(&type_ctx);
    arena_destroy_contents(&arena);
}

// ============================================================================
// Typeof Name Tests
// ============================================================================

TEST_CASE("typeof_names") {
    Arena arena;
    arena_init(&arena, 4096);
    
    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);
    
    CHECK((type_get_typeof_name(type_int(&type_ctx))) == ("int"));
    CHECK((type_get_typeof_name(type_float(&type_ctx))) == ("float"));
    CHECK((type_get_typeof_name(type_bool(&type_ctx))) == ("bool"));
    CHECK((type_get_typeof_name(type_string(&type_ctx))) == ("string"));
    CHECK((type_get_typeof_name(type_null(&type_ctx))) == ("null"));
    CHECK((type_get_typeof_name(type_void(&type_ctx))) == ("void"));
    
    type_context_destroy(&type_ctx);
    arena_destroy_contents(&arena);
}

TEST_CASE("type_from_typeof_name") {
    Arena arena;
    arena_init(&arena, 4096);
    
    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);
    
    CHECK((type_from_typeof_name(&type_ctx, "int")->kind) == (TYPE_INT));
    CHECK((type_from_typeof_name(&type_ctx, "float")->kind) == (TYPE_FLOAT));
    CHECK((type_from_typeof_name(&type_ctx, "bool")->kind) == (TYPE_BOOL));
    CHECK((type_from_typeof_name(&type_ctx, "string")->kind) == (TYPE_STRING));
    CHECK((type_from_typeof_name(&type_ctx, "null")->kind) == (TYPE_NULL));
    CHECK((type_from_typeof_name(&type_ctx, "void")->kind) == (TYPE_VOID));
    
    // Unknown type name returns nullptr
    CHECK_FALSE(type_from_typeof_name(&type_ctx, "unknown_type"));
    
    type_context_destroy(&type_ctx);
    arena_destroy_contents(&arena);
}

// ============================================================================
// Guard Kind Names Tests
// ============================================================================

TEST_CASE("guard_kind_names") {
    CHECK((type_guard_kind_name(GUARD_NONE)) == ("none"));
    CHECK((type_guard_kind_name(GUARD_TYPEOF)) == ("typeof"));
    CHECK((type_guard_kind_name(GUARD_IS)) == ("is"));
    CHECK((type_guard_kind_name(GUARD_NULL_CHECK)) == ("null_check"));
    CHECK((type_guard_kind_name(GUARD_TRUTHINESS)) == ("truthiness"));
    CHECK((type_guard_kind_name(GUARD_INSTANCEOF)) == ("instanceof"));
}

// ============================================================================
// Multiple Narrowings Tests
// ============================================================================

TEST_CASE("multiple_narrowings") {
    Arena arena;
    arena_init(&arena, 4096);
    
    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);
    
    TypeGuardContext ctx;
    type_guard_context_init(&ctx, &arena, &type_ctx);
    
    // Apply multiple guards
    TypeGuard guard1 = {};
    guard1.kind = GUARD_TYPEOF;
    guard1.var_name = "x";
    guard1.var_name_len = 1;
    guard1.narrowed_type = type_int(&type_ctx);
    
    TypeGuard guard2 = {};
    guard2.kind = GUARD_NULL_CHECK;
    guard2.var_name = "y";
    guard2.var_name_len = 1;
    guard2.narrowed_type = type_string(&type_ctx);
    
    type_guard_enter_scope(&ctx);
    type_guard_apply(&ctx, &guard1);
    type_guard_apply(&ctx, &guard2);
    
    // Both should be found
    Type const* x_type = type_guard_lookup_narrowed(&ctx, "x", 1);
    Type const* y_type = type_guard_lookup_narrowed(&ctx, "y", 1);

    REQUIRE(x_type);
    REQUIRE(y_type);
    CHECK((x_type->kind) == (TYPE_INT));
    CHECK((y_type->kind) == (TYPE_STRING));
    
    type_guard_context_destroy(&ctx);
    type_context_destroy(&type_ctx);
    arena_destroy_contents(&arena);
}

TEST_CASE("nested_scope_narrowings") {
    Arena arena;
    arena_init(&arena, 4096);
    
    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);
    
    TypeGuardContext ctx;
    type_guard_context_init(&ctx, &arena, &type_ctx);
    
    TypeGuard outer_guard = {};
    outer_guard.kind = GUARD_NULL_CHECK;
    outer_guard.var_name = "x";
    outer_guard.var_name_len = 1;
    outer_guard.narrowed_type = type_string(&type_ctx);
    
    TypeGuard inner_guard = {};
    inner_guard.kind = GUARD_TYPEOF;
    inner_guard.var_name = "x";
    inner_guard.var_name_len = 1;
    inner_guard.narrowed_type = type_int(&type_ctx);
    
    // Outer scope: x narrowed to string
    type_guard_enter_scope(&ctx);
    type_guard_apply(&ctx, &outer_guard);
    CHECK((type_guard_lookup_narrowed(&ctx, "x", 1)->kind) == (TYPE_STRING));
    
    // Inner scope: x narrowed to int (overrides)
    type_guard_enter_scope(&ctx);
    type_guard_apply(&ctx, &inner_guard);
    CHECK((type_guard_lookup_narrowed(&ctx, "x", 1)->kind) == (TYPE_INT));
    
    // Exit inner scope: back to string
    type_guard_exit_scope(&ctx);
    CHECK((type_guard_lookup_narrowed(&ctx, "x", 1)->kind) == (TYPE_STRING));
    
    // Exit outer scope: no narrowing
    type_guard_exit_scope(&ctx);
    CHECK_FALSE(type_guard_lookup_narrowed(&ctx, "x", 1));
    
    type_guard_context_destroy(&ctx);
    type_context_destroy(&type_ctx);
    arena_destroy_contents(&arena);
}


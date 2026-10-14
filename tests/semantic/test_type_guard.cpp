/**
 * @file test_type_guard.cpp
 * @brief Unit tests for type guard system
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 */

#include "vj/type_guard.hpp"
#include "vj/type.hpp"
using enum TypeKind;
using enum TypeFlags;
#include "vj/arena.hpp"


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

#define ASSERT_STREQ(a, b) ASSERT(strcmp((a), (b)) == 0)
#define ASSERT_TRUE(cond) ASSERT(cond)
#define ASSERT_FALSE(cond) ASSERT(!(cond))
#define ASSERT_NOT_NULL(ptr) ASSERT((ptr) != nullptr)
#define ASSERT_NULL(ptr) ASSERT((ptr) == nullptr)

// ============================================================================
// Context Initialization Tests
// ============================================================================

TEST(context_init) {
    Arena arena;
    arena_init(&arena, 4096);
    
    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);
    
    TypeGuardContext ctx;
    ASSERT_TRUE(type_guard_context_init(&ctx, &arena, &type_ctx));
    
    ASSERT_NOT_NULL(ctx.arena);
    ASSERT_NOT_NULL(ctx.types);
    ASSERT_NULL(ctx.narrowings);
    ASSERT_EQ(ctx.current_depth, 0);
    
    type_guard_context_destroy(&ctx);
    type_context_destroy(&type_ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(context_init_null) {
    Arena arena;
    arena_init(&arena, 4096);
    
    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);
    
    ASSERT_FALSE(type_guard_context_init(nullptr, &arena, &type_ctx));
    
    TypeGuardContext ctx;
    ASSERT_FALSE(type_guard_context_init(&ctx, nullptr, &type_ctx));
    ASSERT_FALSE(type_guard_context_init(&ctx, &arena, nullptr));
    
    type_context_destroy(&type_ctx);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Scope Management Tests
// ============================================================================

TEST(scope_enter_exit) {
    Arena arena;
    arena_init(&arena, 4096);
    
    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);
    
    TypeGuardContext ctx;
    type_guard_context_init(&ctx, &arena, &type_ctx);
    
    ASSERT_EQ(ctx.current_depth, 0);
    
    type_guard_enter_scope(&ctx);
    ASSERT_EQ(ctx.current_depth, 1);
    
    type_guard_enter_scope(&ctx);
    ASSERT_EQ(ctx.current_depth, 2);
    
    type_guard_exit_scope(&ctx);
    ASSERT_EQ(ctx.current_depth, 1);
    
    type_guard_exit_scope(&ctx);
    ASSERT_EQ(ctx.current_depth, 0);
    
    type_guard_context_destroy(&ctx);
    type_context_destroy(&type_ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(scope_narrowing_cleanup) {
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
    ASSERT_NOT_NULL(narrowed);
    ASSERT_EQ(narrowed->kind, TYPE_INT);
    
    // Exit scope - narrowing should be removed
    type_guard_exit_scope(&ctx);
    narrowed = type_guard_lookup_narrowed(&ctx, "x", 1);
    ASSERT_NULL(narrowed);
    
    type_guard_context_destroy(&ctx);
    type_context_destroy(&type_ctx);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Type Narrowing Operations Tests
// ============================================================================

TEST(apply_guard) {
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
    
    ASSERT_EQ(ctx.narrowings_applied, 1);

    Type const* narrowed = type_guard_lookup_narrowed(&ctx, "value", 5);
    ASSERT_NOT_NULL(narrowed);
    ASSERT_EQ(narrowed->kind, TYPE_STRING);
    
    type_guard_context_destroy(&ctx);
    type_context_destroy(&type_ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(lookup_narrowed_not_found) {
    Arena arena;
    arena_init(&arena, 4096);
    
    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);
    
    TypeGuardContext ctx;
    type_guard_context_init(&ctx, &arena, &type_ctx);

    Type const* result = type_guard_lookup_narrowed(&ctx, "nonexistent", 11);
    ASSERT_NULL(result);
    
    type_guard_context_destroy(&ctx);
    type_context_destroy(&type_ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(remove_narrowing) {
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
    ASSERT_NOT_NULL(type_guard_lookup_narrowed(&ctx, "x", 1));
    
    // Remove it
    type_guard_remove_narrowing(&ctx, "x", 1);
    
    // Should be gone
    ASSERT_NULL(type_guard_lookup_narrowed(&ctx, "x", 1));
    
    type_guard_context_destroy(&ctx);
    type_context_destroy(&type_ctx);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Type Operations Tests
// ============================================================================

TEST(type_narrow_exclude) {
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
    ASSERT_NOT_NULL(union_type);
    ASSERT_EQ(union_type->kind, TYPE_UNION);
    
    // Exclude string -> should get int | float
    Type const* narrowed =
        type_narrow_exclude(&type_ctx, union_type, type_string(&type_ctx), &arena);
    ASSERT_NOT_NULL(narrowed);
    ASSERT_EQ(narrowed->kind, TYPE_UNION);
    ASSERT_EQ(narrowed->as.union_type.variant_count, 2);
    
    type_context_destroy(&type_ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(type_narrow_exclude_single) {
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
    ASSERT_NOT_NULL(narrowed);
    ASSERT_EQ(narrowed->kind, TYPE_INT);  // Single type, not union
    
    type_context_destroy(&type_ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(type_narrow_include) {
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
    ASSERT_NOT_NULL(narrowed);
    ASSERT_EQ(narrowed->kind, TYPE_INT);
    
    // Try to include float (not in union) -> should fail
    narrowed = type_narrow_include(union_type, type_float(&type_ctx));
    ASSERT_NULL(narrowed);
    
    type_context_destroy(&type_ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(type_remove_null) {
    Arena arena;
    arena_init(&arena, 4096);
    
    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);
    
    // Create nullable type
    Type* nullable = type_nullable(&type_ctx, type_int(&type_ctx));
    ASSERT_NOT_NULL(nullable);
    ASSERT_TRUE(nullable->flags & TYPE_FLAG_NULLABLE);
    
    // Remove null
    Type const* non_null = type_remove_null(&type_ctx, nullable, &arena);
    ASSERT_NOT_NULL(non_null);
    ASSERT_FALSE(non_null->flags & TYPE_FLAG_NULLABLE);
    
    type_context_destroy(&type_ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(type_is_narrowable) {
    Arena arena;
    arena_init(&arena, 4096);
    
    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);
    
    // Union types are narrowable
    Type* variants[2];
    variants[0] = type_int(&type_ctx);
    variants[1] = type_string(&type_ctx);
    Type* union_type = type_union(&type_ctx, variants, 2, nullptr, 0);
    ASSERT_TRUE(type_is_narrowable(union_type));
    
    // Nullable types are narrowable
    Type* nullable = type_nullable(&type_ctx, type_int(&type_ctx));
    ASSERT_TRUE(type_is_narrowable(nullable));
    
    // Any is narrowable
    ASSERT_TRUE(type_is_narrowable(type_any(&type_ctx)));
    
    // Primitive int is not narrowable
    ASSERT_FALSE(type_is_narrowable(type_int(&type_ctx)));
    
    type_context_destroy(&type_ctx);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Typeof Name Tests
// ============================================================================

TEST(typeof_names) {
    Arena arena;
    arena_init(&arena, 4096);
    
    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);
    
    ASSERT_STREQ(type_get_typeof_name(type_int(&type_ctx)), "int");
    ASSERT_STREQ(type_get_typeof_name(type_float(&type_ctx)), "float");
    ASSERT_STREQ(type_get_typeof_name(type_bool(&type_ctx)), "bool");
    ASSERT_STREQ(type_get_typeof_name(type_string(&type_ctx)), "string");
    ASSERT_STREQ(type_get_typeof_name(type_null(&type_ctx)), "null");
    ASSERT_STREQ(type_get_typeof_name(type_void(&type_ctx)), "void");
    
    type_context_destroy(&type_ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(type_from_typeof_name) {
    Arena arena;
    arena_init(&arena, 4096);
    
    TypeContext type_ctx;
    type_context_init(&type_ctx, &arena);
    
    ASSERT_EQ(type_from_typeof_name(&type_ctx, "int")->kind, TYPE_INT);
    ASSERT_EQ(type_from_typeof_name(&type_ctx, "float")->kind, TYPE_FLOAT);
    ASSERT_EQ(type_from_typeof_name(&type_ctx, "bool")->kind, TYPE_BOOL);
    ASSERT_EQ(type_from_typeof_name(&type_ctx, "string")->kind, TYPE_STRING);
    ASSERT_EQ(type_from_typeof_name(&type_ctx, "null")->kind, TYPE_NULL);
    ASSERT_EQ(type_from_typeof_name(&type_ctx, "void")->kind, TYPE_VOID);
    
    // Unknown type name returns nullptr
    ASSERT_NULL(type_from_typeof_name(&type_ctx, "unknown_type"));
    
    type_context_destroy(&type_ctx);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Guard Kind Names Tests
// ============================================================================

TEST(guard_kind_names) {
    ASSERT_STREQ(type_guard_kind_name(GUARD_NONE), "none");
    ASSERT_STREQ(type_guard_kind_name(GUARD_TYPEOF), "typeof");
    ASSERT_STREQ(type_guard_kind_name(GUARD_IS), "is");
    ASSERT_STREQ(type_guard_kind_name(GUARD_NULL_CHECK), "null_check");
    ASSERT_STREQ(type_guard_kind_name(GUARD_TRUTHINESS), "truthiness");
    ASSERT_STREQ(type_guard_kind_name(GUARD_INSTANCEOF), "instanceof");
    return true;
}

// ============================================================================
// Multiple Narrowings Tests
// ============================================================================

TEST(multiple_narrowings) {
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

    ASSERT_NOT_NULL(x_type);
    ASSERT_NOT_NULL(y_type);
    ASSERT_EQ(x_type->kind, TYPE_INT);
    ASSERT_EQ(y_type->kind, TYPE_STRING);
    
    type_guard_context_destroy(&ctx);
    type_context_destroy(&type_ctx);
    arena_destroy_contents(&arena);
    return true;
}

TEST(nested_scope_narrowings) {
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
    ASSERT_EQ(type_guard_lookup_narrowed(&ctx, "x", 1)->kind, TYPE_STRING);
    
    // Inner scope: x narrowed to int (overrides)
    type_guard_enter_scope(&ctx);
    type_guard_apply(&ctx, &inner_guard);
    ASSERT_EQ(type_guard_lookup_narrowed(&ctx, "x", 1)->kind, TYPE_INT);
    
    // Exit inner scope: back to string
    type_guard_exit_scope(&ctx);
    ASSERT_EQ(type_guard_lookup_narrowed(&ctx, "x", 1)->kind, TYPE_STRING);
    
    // Exit outer scope: no narrowing
    type_guard_exit_scope(&ctx);
    ASSERT_NULL(type_guard_lookup_narrowed(&ctx, "x", 1));
    
    type_guard_context_destroy(&ctx);
    type_context_destroy(&type_ctx);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Main
// ============================================================================

static void run_guard_context_tests(void) {
    printf("Context Initialization Tests:\n");
    RUN_TEST(context_init);
    RUN_TEST(context_init_null);

    printf("\nScope Management Tests:\n");
    RUN_TEST(scope_enter_exit);
    RUN_TEST(scope_narrowing_cleanup);
}

static void run_guard_operation_tests(void) {
    printf("\nType Narrowing Operations Tests:\n");
    RUN_TEST(apply_guard);
    RUN_TEST(lookup_narrowed_not_found);
    RUN_TEST(remove_narrowing);

    printf("\nType Operations Tests:\n");
    RUN_TEST(type_narrow_exclude);
    RUN_TEST(type_narrow_exclude_single);
    RUN_TEST(type_narrow_include);
    RUN_TEST(type_remove_null);
    RUN_TEST(type_is_narrowable);
}

static void run_guard_name_and_scope_tests(void) {
    printf("\nTypeof Name Tests:\n");
    RUN_TEST(typeof_names);
    RUN_TEST(type_from_typeof_name);

    printf("\nGuard Kind Names Tests:\n");
    RUN_TEST(guard_kind_names);

    printf("\nMultiple Narrowings Tests:\n");
    RUN_TEST(multiple_narrowings);
    RUN_TEST(nested_scope_narrowings);
}

int main(void) {
    printf("Running Type Guard Tests\n");
    printf("========================\n\n");

    run_guard_context_tests();
    run_guard_operation_tests();
    run_guard_name_and_scope_tests();
    
    printf("\n========================\n");
    printf("Tests passed: %d\n", tests_passed);
    printf("Tests failed: %d\n", tests_failed);
    printf("Total: %d\n", tests_passed + tests_failed);
    
    return tests_failed > 0 ? 1 : 0;
}

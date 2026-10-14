/**
 * @file test_type_compat.cpp
 * @brief Unit tests for type compatibility checking
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 */

#include "vj/type_compat.hpp"
#include "vj/arena.hpp"
#include "vj/token.hpp"
#include "vj/type.hpp"
using enum CompatLevel;
using enum CoercionKind;
using enum CompatContext;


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
// Test Fixture
// ============================================================================

namespace {

typedef struct {
    Arena arena;
    TypeContext types;
    TypeCompatChecker checker;
} TestFixture;

bool fixture_init(TestFixture* f) {
    arena_init(&f->arena, 8192);
    if (!type_context_init(&f->types, &f->arena)) return false;
    if (!type_compat_init(&f->checker, &f->types, &f->arena)) return false;
    return true;
}

void fixture_destroy(TestFixture* f) {
    type_compat_destroy(&f->checker);
    type_context_destroy(&f->types);
    arena_destroy_contents(&f->arena);
}

// ============================================================================
// Initialization Tests
// ============================================================================

TEST(init_default) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    ASSERT_EQ(f.checker.checks_performed, 0);
    ASSERT_EQ(f.checker.compatible_count, 0);
    ASSERT_TRUE(f.checker.options.strict_nullability);
    ASSERT_TRUE(f.checker.options.allow_widening);
    ASSERT_FALSE(f.checker.options.allow_narrowing);
    
    fixture_destroy(&f);
    return true;
}

TEST(init_with_options) {
    Arena arena;
    arena_init(&arena, 4096);
    
    TypeContext types;
    type_context_init(&types, &arena);
    
    TypeCompatChecker checker;
    CompatOptions const opts = compat_options_strict();
    ASSERT_TRUE(type_compat_init_with_options(&checker, &types, &arena, opts));
    
    ASSERT_FALSE(checker.options.allow_widening);
    ASSERT_FALSE(checker.options.allow_narrowing);
    
    type_compat_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(init_null_params) {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeCompatChecker checker;
    
    ASSERT_FALSE(type_compat_init(nullptr, &types, &arena));
    ASSERT_FALSE(type_compat_init(&checker, nullptr, &arena));
    ASSERT_FALSE(type_compat_init(&checker, &types, nullptr));
    
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

TEST(options_presets) {
    CompatOptions const def = compat_options_default();
    ASSERT_TRUE(def.strict_nullability);
    ASSERT_TRUE(def.allow_widening);
    ASSERT_FALSE(def.allow_narrowing);

    CompatOptions const strict = compat_options_strict();
    ASSERT_TRUE(strict.strict_nullability);
    ASSERT_FALSE(strict.allow_widening);
    ASSERT_FALSE(strict.allow_narrowing);

    CompatOptions const perm = compat_options_permissive();
    ASSERT_FALSE(perm.strict_nullability);
    ASSERT_TRUE(perm.allow_widening);
    ASSERT_TRUE(perm.allow_narrowing);
    ASSERT_TRUE(perm.structural_typing);
    
    return true;
}

// ============================================================================
// Type Equality Tests
// ============================================================================

TEST(equal_primitives) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    // Same primitives are equal
    ASSERT_TRUE(type_compat_equal(type_int(&f.types), type_int(&f.types)));
    ASSERT_TRUE(type_compat_equal(type_float(&f.types), type_float(&f.types)));
    ASSERT_TRUE(type_compat_equal(type_string(&f.types), type_string(&f.types)));
    ASSERT_TRUE(type_compat_equal(type_bool(&f.types), type_bool(&f.types)));
    ASSERT_TRUE(type_compat_equal(type_null(&f.types), type_null(&f.types)));
    ASSERT_TRUE(type_compat_equal(type_void(&f.types), type_void(&f.types)));
    
    // Different primitives are not equal
    ASSERT_FALSE(type_compat_equal(type_int(&f.types), type_float(&f.types)));
    ASSERT_FALSE(type_compat_equal(type_string(&f.types), type_int(&f.types)));
    ASSERT_FALSE(type_compat_equal(type_bool(&f.types), type_string(&f.types)));
    
    fixture_destroy(&f);
    return true;
}

TEST(equal_arrays) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));

    Type const* int_arr = type_array(&f.types, type_int(&f.types), -1);
    Type const* int_arr2 = type_array(&f.types, type_int(&f.types), -1);
    Type const* float_arr = type_array(&f.types, type_float(&f.types), -1);
    Type const* int_arr_fixed = type_array(&f.types, type_int(&f.types), 5);

    ASSERT_TRUE(type_compat_equal(int_arr, int_arr2));
    ASSERT_FALSE(type_compat_equal(int_arr, float_arr));
    ASSERT_FALSE(type_compat_equal(int_arr, int_arr_fixed));
    
    fixture_destroy(&f);
    return true;
}

TEST(equal_functions) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    Type* params1[] = {type_int(&f.types), type_string(&f.types)};
    Type* params2[] = {type_int(&f.types), type_string(&f.types)};
    Type* params3[] = {type_int(&f.types)};

    Type const* fn1 = type_function(&f.types, params1, 2, type_bool(&f.types), false);
    Type const* fn2 = type_function(&f.types, params2, 2, type_bool(&f.types), false);
    Type const* fn3 = type_function(&f.types, params3, 1, type_bool(&f.types), false);
    Type const* fn4 = type_function(&f.types, params1, 2, type_int(&f.types), false);

    ASSERT_TRUE(type_compat_equal(fn1, fn2));
    ASSERT_FALSE(type_compat_equal(fn1, fn3));  // Different param count
    ASSERT_FALSE(type_compat_equal(fn1, fn4));  // Different return type
    
    fixture_destroy(&f);
    return true;
}

TEST(equal_structs) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    TypeField fields1[] = {{"x", 1, type_int(&f.types), false, false}};
    TypeField const fields2[] = {{"y", 1, type_int(&f.types), false, false}};
    (void)fields2;

    Type const* s1 = type_struct(&f.types, "Point", 5, fields1, 1);
    Type const* s2 = type_struct(&f.types, "Point", 5, fields1, 1);
    Type const* s3 = type_struct(&f.types, "Vector", 6, fields1, 1);

    ASSERT_TRUE(type_compat_equal(s1, s2));  // Same name
    ASSERT_FALSE(type_compat_equal(s1, s3)); // Different name
    
    fixture_destroy(&f);
    return true;
}

// ============================================================================
// Assignability Tests
// ============================================================================

TEST(assignable_same_type) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    ASSERT_TRUE(type_compat_assignable(&f.checker, type_int(&f.types), type_int(&f.types)));
    ASSERT_TRUE(type_compat_assignable(&f.checker, type_string(&f.types), type_string(&f.types)));
    ASSERT_TRUE(type_compat_assignable(&f.checker, type_bool(&f.types), type_bool(&f.types)));
    
    fixture_destroy(&f);
    return true;
}

TEST(assignable_int_to_float) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    // Int can be assigned to float (widening)
    ASSERT_TRUE(type_compat_assignable(&f.checker, type_float(&f.types), type_int(&f.types)));
    
    // Float cannot be implicitly assigned to int (narrowing)
    ASSERT_FALSE(type_compat_assignable(&f.checker, type_int(&f.types), type_float(&f.types)));
    
    fixture_destroy(&f);
    return true;
}

TEST(assignable_null_to_nullable) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));

    Type const* nullable_int = type_nullable(&f.types, type_int(&f.types));

    // Null can be assigned to nullable type
    ASSERT_TRUE(type_compat_assignable(&f.checker, nullable_int, type_null(&f.types)));
    
    // Int can be assigned to nullable int
    ASSERT_TRUE(type_compat_assignable(&f.checker, nullable_int, type_int(&f.types)));
    
    // Null cannot be assigned to non-nullable type
    ASSERT_FALSE(type_compat_assignable(&f.checker, type_int(&f.types), type_null(&f.types)));
    
    fixture_destroy(&f);
    return true;
}

TEST(assignable_to_any) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    // Anything can be assigned to any (but requires cast by default)
    CompatResult const r = type_compat_check(&f.checker, type_any(&f.types), type_int(&f.types));
    ASSERT_EQ(r.level, COMPAT_SUBTYPE);
    
    fixture_destroy(&f);
    return true;
}

TEST(assignable_never) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    // Never can be assigned to anything (bottom type)
    ASSERT_TRUE(type_compat_assignable(&f.checker, type_int(&f.types), type_never(&f.types)));
    ASSERT_TRUE(type_compat_assignable(&f.checker, type_string(&f.types), type_never(&f.types)));
    
    fixture_destroy(&f);
    return true;
}

// ============================================================================
// Subtype Tests
// ============================================================================

TEST(subtype_primitives) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    // Same type is subtype of itself
    ASSERT_TRUE(type_compat_is_subtype(&f.checker, type_int(&f.types), type_int(&f.types)));
    
    // Int is subtype of float (with widening enabled)
    ASSERT_TRUE(type_compat_is_subtype(&f.checker, type_float(&f.types), type_int(&f.types)));
    
    // Float is not subtype of int
    ASSERT_FALSE(type_compat_is_subtype(&f.checker, type_int(&f.types), type_float(&f.types)));
    
    fixture_destroy(&f);
    return true;
}

TEST(subtype_never_any) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    // Never is subtype of everything
    ASSERT_TRUE(type_compat_is_subtype(&f.checker, type_int(&f.types), type_never(&f.types)));
    ASSERT_TRUE(type_compat_is_subtype(&f.checker, type_any(&f.types), type_never(&f.types)));
    
    // Everything is subtype of any
    ASSERT_TRUE(type_compat_is_subtype(&f.checker, type_any(&f.types), type_int(&f.types)));
    ASSERT_TRUE(type_compat_is_subtype(&f.checker, type_any(&f.types), type_string(&f.types)));
    
    fixture_destroy(&f);
    return true;
}

TEST(subtype_nullable) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));

    Type const* nullable_int = type_nullable(&f.types, type_int(&f.types));

    // T is subtype of T?
    ASSERT_TRUE(type_compat_is_subtype(&f.checker, nullable_int, type_int(&f.types)));
    
    // null is subtype of T?
    ASSERT_TRUE(type_compat_is_subtype(&f.checker, nullable_int, type_null(&f.types)));
    
    fixture_destroy(&f);
    return true;
}

TEST(subtype_arrays) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));

    Type const* int_arr = type_array(&f.types, type_int(&f.types), -1);
    Type const* float_arr = type_array(&f.types, type_float(&f.types), -1);

    // [int] is subtype of [float] (covariance with widening)
    ASSERT_TRUE(type_compat_is_subtype(&f.checker, float_arr, int_arr));
    
    fixture_destroy(&f);
    return true;
}

// ============================================================================
// Coercion Tests
// ============================================================================

TEST(coercion_int_to_float) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));

    CoercionKind const c =
        type_compat_get_coercion(&f.checker, type_float(&f.types), type_int(&f.types));
    ASSERT_EQ(c, COERCE_INT_TO_FLOAT);
    ASSERT_TRUE(type_compat_coercion_safe(c));
    ASSERT_FALSE(type_compat_coercion_requires_cast(c));
    
    fixture_destroy(&f);
    return true;
}

TEST(coercion_float_to_int) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));

    CoercionKind const c =
        type_compat_get_coercion(&f.checker, type_int(&f.types), type_float(&f.types));
    ASSERT_EQ(c, COERCE_FLOAT_TO_INT);
    ASSERT_FALSE(type_compat_coercion_safe(c));
    ASSERT_TRUE(type_compat_coercion_requires_cast(c));
    
    fixture_destroy(&f);
    return true;
}

TEST(coercion_to_nullable) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));

    Type const* nullable_int = type_nullable(&f.types, type_int(&f.types));

    CoercionKind const c1 = type_compat_get_coercion(&f.checker, nullable_int, type_null(&f.types));
    ASSERT_EQ(c1, COERCE_NULL_TO_NULLABLE);

    CoercionKind const c2 = type_compat_get_coercion(&f.checker, nullable_int, type_int(&f.types));
    ASSERT_EQ(c2, COERCE_TO_NULLABLE);
    
    fixture_destroy(&f);
    return true;
}

TEST(coercion_names) {
    ASSERT_TRUE(strcmp(type_compat_coercion_name(COERCE_NONE), "none") == 0);
    ASSERT_TRUE(strcmp(type_compat_coercion_name(COERCE_INT_TO_FLOAT), "int_to_float") == 0);
    ASSERT_TRUE(strcmp(type_compat_coercion_name(COERCE_FLOAT_TO_INT), "float_to_int") == 0);
    return true;
}

// ============================================================================
// Castability Tests
// ============================================================================

TEST(castable_float_to_int) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    // Float can be cast to int (even though not implicitly assignable)
    ASSERT_TRUE(type_compat_castable(&f.checker, type_int(&f.types), type_float(&f.types)));
    
    fixture_destroy(&f);
    return true;
}

TEST(castable_from_any) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    // Any can be cast to anything
    ASSERT_TRUE(type_compat_castable(&f.checker, type_int(&f.types), type_any(&f.types)));
    ASSERT_TRUE(type_compat_castable(&f.checker, type_string(&f.types), type_any(&f.types)));
    
    fixture_destroy(&f);
    return true;
}

// ============================================================================
// Join/Meet Tests (Type Lattice)
// ============================================================================

TEST(join_same_type) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));

    Type const* result = type_compat_join(&f.checker, type_int(&f.types), type_int(&f.types));
    ASSERT_TRUE(type_compat_equal(result, type_int(&f.types)));
    
    fixture_destroy(&f);
    return true;
}

TEST(join_numeric) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    // Join of int and float is float
    Type const* result = type_compat_join(&f.checker, type_int(&f.types), type_float(&f.types));
    ASSERT_TRUE(type_compat_equal(result, type_float(&f.types)));
    
    fixture_destroy(&f);
    return true;
}

TEST(join_with_null) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    // Join of null and T is T?
    Type const* result = type_compat_join(&f.checker, type_null(&f.types), type_int(&f.types));
    ASSERT_TRUE(type_is_nullable(result));
    
    fixture_destroy(&f);
    return true;
}

TEST(join_with_never) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    // Join of never and T is T
    Type const* result = type_compat_join(&f.checker, type_never(&f.types), type_int(&f.types));
    ASSERT_TRUE(type_compat_equal(result, type_int(&f.types)));
    
    fixture_destroy(&f);
    return true;
}

TEST(join_with_any) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    // Join of any and T is any
    Type const* result = type_compat_join(&f.checker, type_any(&f.types), type_int(&f.types));
    ASSERT_TRUE(type_compat_equal(result, type_any(&f.types)));
    
    fixture_destroy(&f);
    return true;
}

TEST(join_arrays) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));

    Type const* int_arr = type_array(&f.types, type_int(&f.types), -1);
    Type const* float_arr = type_array(&f.types, type_float(&f.types), -1);

    // Join of [int] and [float] is [float]
    Type const* result = type_compat_join(&f.checker, int_arr, float_arr);
    ASSERT_TRUE(type_is_array(result));
    ASSERT_TRUE(type_compat_equal(type_array_element(result), type_float(&f.types)));
    
    fixture_destroy(&f);
    return true;
}

TEST(meet_numeric) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    // Meet of int and float is int (narrower)
    Type const* result = type_compat_meet(&f.checker, type_int(&f.types), type_float(&f.types));
    ASSERT_TRUE(type_compat_equal(result, type_int(&f.types)));
    
    fixture_destroy(&f);
    return true;
}

TEST(meet_with_any) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    // Meet of any and T is T
    Type const* result = type_compat_meet(&f.checker, type_any(&f.types), type_int(&f.types));
    ASSERT_TRUE(type_compat_equal(result, type_int(&f.types)));
    
    fixture_destroy(&f);
    return true;
}

TEST(common_type) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    Type* types[] = {type_int(&f.types), type_float(&f.types), type_int(&f.types)};
    Type const* result = type_compat_common(&f.checker, types, 3);
    ASSERT_TRUE(type_compat_equal(result, type_float(&f.types)));
    
    fixture_destroy(&f);
    return true;
}

// ============================================================================
// Compound Type Compatibility Tests
// ============================================================================

TEST(array_compat) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));

    Type const* int_arr = type_array(&f.types, type_int(&f.types), -1);
    Type const* int_arr2 = type_array(&f.types, type_int(&f.types), -1);
    Type const* float_arr = type_array(&f.types, type_float(&f.types), -1);

    // Same element type
    CompatResult const r1 = type_compat_check_array(&f.checker, int_arr, int_arr2);
    ASSERT_EQ(r1.level, COMPAT_EXACT);
    
    // Int to float element
    CompatResult const r2 = type_compat_check_array(&f.checker, float_arr, int_arr);
    ASSERT_NE(r2.level, COMPAT_NONE);
    
    fixture_destroy(&f);
    return true;
}

TEST(function_compat) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    Type* params1[] = {type_int(&f.types)};
    Type const* fn1 = type_function(&f.types, params1, 1, type_string(&f.types), false);
    Type const* fn2 = type_function(&f.types, params1, 1, type_string(&f.types), false);

    CompatResult const r = type_compat_check_function(&f.checker, fn1, fn2);
    ASSERT_EQ(r.level, COMPAT_SUBTYPE);
    
    fixture_destroy(&f);
    return true;
}

TEST(struct_compat_nominal) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    TypeField fields[] = {{"x", 1, type_int(&f.types), false, false}};
    Type const* s1 = type_struct(&f.types, "Point", 5, fields, 1);
    Type const* s2 = type_struct(&f.types, "Point", 5, fields, 1);
    Type const* s3 = type_struct(&f.types, "Vector", 6, fields, 1);

    // Same name = compatible
    CompatResult const r1 = type_compat_check_struct(&f.checker, s1, s2);
    ASSERT_EQ(r1.level, COMPAT_EXACT);
    
    // Different name = incompatible (nominal typing)
    CompatResult const r2 = type_compat_check_struct(&f.checker, s1, s3);
    ASSERT_EQ(r2.level, COMPAT_NONE);
    
    fixture_destroy(&f);
    return true;
}

TEST(struct_compat_structural) {
    Arena arena;
    arena_init(&arena, 8192);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeCompatChecker checker;
    CompatOptions const opts = compat_options_permissive();  // structural_typing = true
    type_compat_init_with_options(&checker, &types, &arena, opts);
    
    TypeField fields1[] = {{"x", 1, type_int(&types), false, false}};
    TypeField fields2[] = {
        {"x", 1, type_int(&types), false, false},
        {"y", 1, type_int(&types), false, false}
    };

    Type const* s1 = type_struct(&types, "Base", 4, fields1, 1);
    Type const* s2 = type_struct(&types, "Extended", 8, fields2, 2);

    // s2 has all fields of s1, so compatible with structural typing
    CompatResult const r = type_compat_check_struct(&checker, s1, s2);
    ASSERT_EQ(r.level, COMPAT_SUBTYPE);
    ASSERT_EQ(r.coercion, COERCE_STRUCT_WIDEN);
    
    type_compat_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Type Category Tests
// ============================================================================

TEST(is_arithmetic) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    ASSERT_TRUE(type_compat_is_arithmetic(type_int(&f.types)));
    ASSERT_TRUE(type_compat_is_arithmetic(type_float(&f.types)));
    ASSERT_FALSE(type_compat_is_arithmetic(type_string(&f.types)));
    ASSERT_FALSE(type_compat_is_arithmetic(type_bool(&f.types)));
    
    fixture_destroy(&f);
    return true;
}

TEST(is_comparable) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    ASSERT_TRUE(type_compat_is_comparable(type_int(&f.types)));
    ASSERT_TRUE(type_compat_is_comparable(type_float(&f.types)));
    ASSERT_TRUE(type_compat_is_comparable(type_string(&f.types)));
    ASSERT_FALSE(type_compat_is_comparable(type_bool(&f.types)));
    
    fixture_destroy(&f);
    return true;
}

TEST(is_equatable) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    ASSERT_TRUE(type_compat_is_equatable(type_int(&f.types)));
    ASSERT_TRUE(type_compat_is_equatable(type_bool(&f.types)));
    ASSERT_TRUE(type_compat_is_equatable(type_string(&f.types)));
    ASSERT_TRUE(type_compat_is_equatable(type_null(&f.types)));
    ASSERT_FALSE(type_compat_is_equatable(type_void(&f.types)));
    
    fixture_destroy(&f);
    return true;
}

TEST(is_indexable) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));

    Type const* arr = type_array(&f.types, type_int(&f.types), -1);

    ASSERT_TRUE(type_compat_is_indexable(arr));
    ASSERT_TRUE(type_compat_is_indexable(type_string(&f.types)));
    ASSERT_FALSE(type_compat_is_indexable(type_int(&f.types)));
    
    fixture_destroy(&f);
    return true;
}

TEST(is_callable) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));

    Type const* fn = type_function(&f.types, nullptr, 0, type_void(&f.types), false);

    ASSERT_TRUE(type_compat_is_callable(fn));
    ASSERT_FALSE(type_compat_is_callable(type_int(&f.types)));
    
    fixture_destroy(&f);
    return true;
}

TEST(is_hashable) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    ASSERT_TRUE(type_compat_is_hashable(type_int(&f.types)));
    ASSERT_TRUE(type_compat_is_hashable(type_string(&f.types)));
    ASSERT_TRUE(type_compat_is_hashable(type_bool(&f.types)));
    ASSERT_FALSE(type_compat_is_hashable(type_array(&f.types, type_int(&f.types), -1)));
    
    fixture_destroy(&f);
    return true;
}

// ============================================================================
// Binary Operation Tests
// ============================================================================

TEST(binary_arithmetic) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    Type* result;
    
    // int + int = int
    CompatResult const r1 = type_compat_check_binary_op(&f.checker, TOKEN_PLUS, type_int(&f.types),
                                                        type_int(&f.types), &result);
    ASSERT_NE(r1.level, COMPAT_NONE);
    ASSERT_TRUE(type_compat_equal(result, type_int(&f.types)));
    
    // int + float = float
    CompatResult const r2 = type_compat_check_binary_op(&f.checker, TOKEN_PLUS, type_int(&f.types),
                                                        type_float(&f.types), &result);
    ASSERT_NE(r2.level, COMPAT_NONE);
    ASSERT_TRUE(type_compat_equal(result, type_float(&f.types)));
    
    fixture_destroy(&f);
    return true;
}

TEST(binary_string_concat) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    Type* result;
    
    // string + string = string
    CompatResult const r = type_compat_check_binary_op(
        &f.checker, TOKEN_PLUS, type_string(&f.types), type_string(&f.types), &result);
    ASSERT_NE(r.level, COMPAT_NONE);
    ASSERT_TRUE(type_compat_equal(result, type_string(&f.types)));
    
    fixture_destroy(&f);
    return true;
}

TEST(binary_comparison) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    Type* result;
    
    // int < int = bool
    CompatResult const r = type_compat_check_binary_op(&f.checker, TOKEN_LESS, type_int(&f.types),
                                                       type_int(&f.types), &result);
    ASSERT_NE(r.level, COMPAT_NONE);
    ASSERT_TRUE(type_compat_equal(result, type_bool(&f.types)));
    
    fixture_destroy(&f);
    return true;
}

TEST(binary_logical) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    Type* result;
    
    // bool && bool = bool
    CompatResult const r = type_compat_check_binary_op(&f.checker, TOKEN_AND, type_bool(&f.types),
                                                       type_bool(&f.types), &result);
    ASSERT_NE(r.level, COMPAT_NONE);
    ASSERT_TRUE(type_compat_equal(result, type_bool(&f.types)));
    
    // int && int = error
    CompatResult const r2 = type_compat_check_binary_op(&f.checker, TOKEN_AND, type_int(&f.types),
                                                        type_int(&f.types), &result);
    ASSERT_EQ(r2.level, COMPAT_NONE);
    
    fixture_destroy(&f);
    return true;
}

TEST(binary_bitwise) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    Type* result;
    
    // int | int = int
    CompatResult const r = type_compat_check_binary_op(&f.checker, TOKEN_BIT_OR, type_int(&f.types),
                                                       type_int(&f.types), &result);
    ASSERT_NE(r.level, COMPAT_NONE);
    ASSERT_TRUE(type_compat_equal(result, type_int(&f.types)));
    
    // float | float = error (bitwise requires int)
    CompatResult const r2 = type_compat_check_binary_op(
        &f.checker, TOKEN_BIT_OR, type_float(&f.types), type_float(&f.types), &result);
    ASSERT_EQ(r2.level, COMPAT_NONE);
    
    fixture_destroy(&f);
    return true;
}

// ============================================================================
// Unary Operation Tests
// ============================================================================

TEST(unary_negation) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    Type* result;
    
    // -int = int
    CompatResult const r1 =
        type_compat_check_unary_op(&f.checker, TOKEN_MINUS, type_int(&f.types), &result);
    ASSERT_NE(r1.level, COMPAT_NONE);
    ASSERT_TRUE(type_compat_equal(result, type_int(&f.types)));
    
    // -float = float
    CompatResult const r2 =
        type_compat_check_unary_op(&f.checker, TOKEN_MINUS, type_float(&f.types), &result);
    ASSERT_NE(r2.level, COMPAT_NONE);
    ASSERT_TRUE(type_compat_equal(result, type_float(&f.types)));
    
    // -string = error
    CompatResult const r3 =
        type_compat_check_unary_op(&f.checker, TOKEN_MINUS, type_string(&f.types), &result);
    ASSERT_EQ(r3.level, COMPAT_NONE);
    
    fixture_destroy(&f);
    return true;
}

TEST(unary_logical_not) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    Type* result;
    
    // !bool = bool
    CompatResult const r =
        type_compat_check_unary_op(&f.checker, TOKEN_NOT, type_bool(&f.types), &result);
    ASSERT_NE(r.level, COMPAT_NONE);
    ASSERT_TRUE(type_compat_equal(result, type_bool(&f.types)));
    
    // !int = error
    CompatResult const r2 =
        type_compat_check_unary_op(&f.checker, TOKEN_NOT, type_int(&f.types), &result);
    ASSERT_EQ(r2.level, COMPAT_NONE);
    
    fixture_destroy(&f);
    return true;
}

// ============================================================================
// Context-Specific Tests
// ============================================================================

TEST(context_comparison) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    // In comparison context, int and float can be compared
    CompatResult const r = type_compat_check_context(&f.checker, type_int(&f.types),
                                                     type_float(&f.types), COMPAT_CTX_COMPARISON);
    ASSERT_NE(r.level, COMPAT_NONE);
    
    fixture_destroy(&f);
    return true;
}

TEST(context_equality_null) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));

    Type const* nullable_int = type_nullable(&f.types, type_int(&f.types));

    // In equality context, null can equal nullable
    CompatResult const r = type_compat_check_context(&f.checker, type_null(&f.types), nullable_int,
                                                     COMPAT_CTX_EQUALITY);
    ASSERT_NE(r.level, COMPAT_NONE);
    
    fixture_destroy(&f);
    return true;
}

// ============================================================================
// Statistics Tests
// ============================================================================

TEST(stats_tracking) {
    TestFixture f;
    ASSERT_TRUE(fixture_init(&f));
    
    ASSERT_EQ(f.checker.checks_performed, 0);
    
    type_compat_check(&f.checker, type_int(&f.types), type_int(&f.types));
    ASSERT_EQ(f.checker.checks_performed, 1);
    ASSERT_EQ(f.checker.compatible_count, 1);
    
    type_compat_check(&f.checker, type_float(&f.types), type_int(&f.types));
    ASSERT_EQ(f.checker.checks_performed, 2);
    ASSERT_EQ(f.checker.coercions_applied, 1);
    
    type_compat_reset_stats(&f.checker);
    ASSERT_EQ(f.checker.checks_performed, 0);
    
    fixture_destroy(&f);
    return true;
}

// ============================================================================
// Utility Tests
// ============================================================================

TEST(level_names) {
    ASSERT_TRUE(strcmp(type_compat_level_name(COMPAT_NONE), "incompatible") == 0);
    ASSERT_TRUE(strcmp(type_compat_level_name(COMPAT_EXACT), "exact") == 0);
    ASSERT_TRUE(strcmp(type_compat_level_name(COMPAT_SUBTYPE), "subtype") == 0);
    return true;
}

TEST(context_names) {
    ASSERT_TRUE(strcmp(type_compat_context_name(COMPAT_CTX_ASSIGNMENT), "assignment") == 0);
    ASSERT_TRUE(strcmp(type_compat_context_name(COMPAT_CTX_RETURN), "return") == 0);
    ASSERT_TRUE(strcmp(type_compat_context_name(COMPAT_CTX_CAST), "cast") == 0);
    return true;
}

TEST(result_constructors) {
    CompatResult const ok = type_compat_result_ok(COMPAT_EXACT, COERCE_NONE);
    ASSERT_EQ(ok.level, COMPAT_EXACT);
    ASSERT_EQ(ok.coercion, COERCE_NONE);
    ASSERT_FALSE(ok.requires_cast);
    ASSERT_EQ(ok.reason, nullptr);

    CompatResult const err = type_compat_result_error("test error");
    ASSERT_EQ(err.level, COMPAT_NONE);
    ASSERT_TRUE(strcmp(err.reason, "test error") == 0);
    
    return true;
}

// ============================================================================
// Main
// ============================================================================

} // namespace

static void run_type_compat_initial_tests(void) {
    printf("\nRunning Type Compatibility Tests\n");
    printf("=================================\n");
    
    printf("\nInitialization Tests:\n");
    RUN_TEST(init_default);
    RUN_TEST(init_with_options);
    RUN_TEST(init_null_params);
    RUN_TEST(options_presets);
    
    printf("\nType Equality Tests:\n");
    RUN_TEST(equal_primitives);
    RUN_TEST(equal_arrays);
    RUN_TEST(equal_functions);
    RUN_TEST(equal_structs);

}

static void run_type_compat_assignability_tests(void) {
    
    printf("\nAssignability Tests:\n");
    RUN_TEST(assignable_same_type);
    RUN_TEST(assignable_int_to_float);
    RUN_TEST(assignable_null_to_nullable);
    RUN_TEST(assignable_to_any);
    RUN_TEST(assignable_never);

}

static void run_type_compat_subtype_tests(void) {
    
    printf("\nSubtype Tests:\n");
    RUN_TEST(subtype_primitives);
    RUN_TEST(subtype_never_any);
    RUN_TEST(subtype_nullable);
    RUN_TEST(subtype_arrays);

}

static void run_type_compat_coercion_tests(void) {
    
    printf("\nCoercion Tests:\n");
    RUN_TEST(coercion_int_to_float);
    RUN_TEST(coercion_float_to_int);
    RUN_TEST(coercion_to_nullable);
    RUN_TEST(coercion_names);
    
    printf("\nCastability Tests:\n");
    RUN_TEST(castable_float_to_int);
    RUN_TEST(castable_from_any);

}

static void run_type_compat_compound_tests(void) {
    
    printf("\nJoin/Meet Tests:\n");
    RUN_TEST(join_same_type);
    RUN_TEST(join_numeric);
    RUN_TEST(join_with_null);
    RUN_TEST(join_with_never);
    RUN_TEST(join_with_any);
    RUN_TEST(join_arrays);
    RUN_TEST(meet_numeric);
    RUN_TEST(meet_with_any);
    RUN_TEST(common_type);

}

static void run_type_compat_struct_tests(void) {
    
    printf("\nCompound Type Tests:\n");
    RUN_TEST(array_compat);
    RUN_TEST(function_compat);
    RUN_TEST(struct_compat_nominal);
    RUN_TEST(struct_compat_structural);

}

static void run_type_compat_operation_tests(void) {
    
    printf("\nType Category Tests:\n");
    RUN_TEST(is_arithmetic);
    RUN_TEST(is_comparable);
    RUN_TEST(is_equatable);
    RUN_TEST(is_indexable);
    RUN_TEST(is_callable);
    RUN_TEST(is_hashable);

}

static void run_type_compat_binary_tests(void) {
    
    printf("\nBinary Operation Tests:\n");
    RUN_TEST(binary_arithmetic);
    RUN_TEST(binary_string_concat);
    RUN_TEST(binary_comparison);
    RUN_TEST(binary_logical);
    RUN_TEST(binary_bitwise);

}

static void run_type_compat_unary_tests(void) {
    
    printf("\nUnary Operation Tests:\n");
    RUN_TEST(unary_negation);
    RUN_TEST(unary_logical_not);

}

static void run_type_compat_metadata_tests(void) {
    
    printf("\nContext Tests:\n");
    RUN_TEST(context_comparison);
    RUN_TEST(context_equality_null);
    
    printf("\nStatistics Tests:\n");
    RUN_TEST(stats_tracking);
    
    printf("\nUtility Tests:\n");
    RUN_TEST(level_names);
    RUN_TEST(context_names);
    RUN_TEST(result_constructors);
}

int main(void) {
    run_type_compat_initial_tests();
    run_type_compat_assignability_tests();
    run_type_compat_subtype_tests();
    run_type_compat_coercion_tests();
    run_type_compat_compound_tests();
    run_type_compat_struct_tests();
    run_type_compat_operation_tests();
    run_type_compat_binary_tests();
    run_type_compat_unary_tests();
    run_type_compat_metadata_tests();

    printf("\n=================================\n");
    printf("Tests passed: %d\n", tests_passed);
    printf("Tests failed: %d\n", tests_failed);
    
    return tests_failed > 0 ? 1 : 0;
}

/**
 * @file test_type_compat.cpp
 * @brief Unit tests for type compatibility checking
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 */

#include "doctest/doctest.h"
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

TEST_CASE("type_compat_init_default") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    REQUIRE((f.checker.checks_performed) == (0));
    REQUIRE((f.checker.compatible_count) == (0));
    REQUIRE_UNARY(f.checker.options.strict_nullability);
    REQUIRE_UNARY(f.checker.options.allow_widening);
    REQUIRE_FALSE(f.checker.options.allow_narrowing);

    fixture_destroy(&f);

}

TEST_CASE("type_compat_init_with_options") {
    Arena arena;
    arena_init(&arena, 4096);

    TypeContext types;
    type_context_init(&types, &arena);

    TypeCompatChecker checker;
    CompatOptions const opts = compat_options_strict();
    REQUIRE_UNARY(type_compat_init_with_options(&checker, &types, &arena, opts));

    REQUIRE_FALSE(checker.options.allow_widening);
    REQUIRE_FALSE(checker.options.allow_narrowing);

    type_compat_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_compat_init_null_params") {
    Arena arena;
    arena_init(&arena, 4096);
    TypeContext types;
    type_context_init(&types, &arena);
    TypeCompatChecker checker;

    REQUIRE_FALSE(type_compat_init(nullptr, &types, &arena));
    REQUIRE_FALSE(type_compat_init(&checker, nullptr, &arena));
    REQUIRE_FALSE(type_compat_init(&checker, &types, nullptr));

    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

TEST_CASE("type_compat_options_presets") {
    CompatOptions const def = compat_options_default();
    REQUIRE_UNARY(def.strict_nullability);
    REQUIRE_UNARY(def.allow_widening);
    REQUIRE_FALSE(def.allow_narrowing);

    CompatOptions const strict = compat_options_strict();
    REQUIRE_UNARY(strict.strict_nullability);
    REQUIRE_FALSE(strict.allow_widening);
    REQUIRE_FALSE(strict.allow_narrowing);

    CompatOptions const perm = compat_options_permissive();
    REQUIRE_FALSE(perm.strict_nullability);
    REQUIRE_UNARY(perm.allow_widening);
    REQUIRE_UNARY(perm.allow_narrowing);
    REQUIRE_UNARY(perm.structural_typing);


}

// ============================================================================
// Type Equality Tests
// ============================================================================

TEST_CASE("type_compat_equal_primitives") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    // Same primitives are equal
    REQUIRE_UNARY(type_compat_equal(type_int(&f.types), type_int(&f.types)));
    REQUIRE_UNARY(type_compat_equal(type_float(&f.types), type_float(&f.types)));
    REQUIRE_UNARY(type_compat_equal(type_string(&f.types), type_string(&f.types)));
    REQUIRE_UNARY(type_compat_equal(type_bool(&f.types), type_bool(&f.types)));
    REQUIRE_UNARY(type_compat_equal(type_null(&f.types), type_null(&f.types)));
    REQUIRE_UNARY(type_compat_equal(type_void(&f.types), type_void(&f.types)));

    // Different primitives are not equal
    REQUIRE_FALSE(type_compat_equal(type_int(&f.types), type_float(&f.types)));
    REQUIRE_FALSE(type_compat_equal(type_string(&f.types), type_int(&f.types)));
    REQUIRE_FALSE(type_compat_equal(type_bool(&f.types), type_string(&f.types)));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_equal_arrays") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    Type const* int_arr = type_array(&f.types, type_int(&f.types), -1);
    Type const* int_arr2 = type_array(&f.types, type_int(&f.types), -1);
    Type const* float_arr = type_array(&f.types, type_float(&f.types), -1);
    Type const* int_arr_fixed = type_array(&f.types, type_int(&f.types), 5);

    REQUIRE_UNARY(type_compat_equal(int_arr, int_arr2));
    REQUIRE_FALSE(type_compat_equal(int_arr, float_arr));
    REQUIRE_FALSE(type_compat_equal(int_arr, int_arr_fixed));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_equal_functions") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    Type* params1[] = {type_int(&f.types), type_string(&f.types)};
    Type* params2[] = {type_int(&f.types), type_string(&f.types)};
    Type* params3[] = {type_int(&f.types)};

    Type const* fn1 = type_function(&f.types, params1, 2, type_bool(&f.types), false);
    Type const* fn2 = type_function(&f.types, params2, 2, type_bool(&f.types), false);
    Type const* fn3 = type_function(&f.types, params3, 1, type_bool(&f.types), false);
    Type const* fn4 = type_function(&f.types, params1, 2, type_int(&f.types), false);

    REQUIRE_UNARY(type_compat_equal(fn1, fn2));
    REQUIRE_FALSE(type_compat_equal(fn1, fn3));  // Different param count
    REQUIRE_FALSE(type_compat_equal(fn1, fn4));  // Different return type

    fixture_destroy(&f);

}

TEST_CASE("type_compat_equal_structs") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    TypeField fields1[] = {{"x", 1, type_int(&f.types), false, false}};
    TypeField const fields2[] = {{"y", 1, type_int(&f.types), false, false}};
    (void)fields2;

    Type const* s1 = type_struct(&f.types, "Point", 5, fields1, 1);
    Type const* s2 = type_struct(&f.types, "Point", 5, fields1, 1);
    Type const* s3 = type_struct(&f.types, "Vector", 6, fields1, 1);

    REQUIRE_UNARY(type_compat_equal(s1, s2));  // Same name
    REQUIRE_FALSE(type_compat_equal(s1, s3)); // Different name

    fixture_destroy(&f);

}

// ============================================================================
// Assignability Tests
// ============================================================================

TEST_CASE("type_compat_assignable_same_type") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    REQUIRE_UNARY(type_compat_assignable(&f.checker, type_int(&f.types), type_int(&f.types)));
    REQUIRE_UNARY(type_compat_assignable(&f.checker, type_string(&f.types), type_string(&f.types)));
    REQUIRE_UNARY(type_compat_assignable(&f.checker, type_bool(&f.types), type_bool(&f.types)));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_assignable_int_to_float") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    // Int can be assigned to float (widening)
    REQUIRE_UNARY(type_compat_assignable(&f.checker, type_float(&f.types), type_int(&f.types)));

    // Float cannot be implicitly assigned to int (narrowing)
    REQUIRE_FALSE(type_compat_assignable(&f.checker, type_int(&f.types), type_float(&f.types)));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_assignable_null_to_nullable") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    Type const* nullable_int = type_nullable(&f.types, type_int(&f.types));

    // Null can be assigned to nullable type
    REQUIRE_UNARY(type_compat_assignable(&f.checker, nullable_int, type_null(&f.types)));

    // Int can be assigned to nullable int
    REQUIRE_UNARY(type_compat_assignable(&f.checker, nullable_int, type_int(&f.types)));

    // Null cannot be assigned to non-nullable type
    REQUIRE_FALSE(type_compat_assignable(&f.checker, type_int(&f.types), type_null(&f.types)));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_assignable_to_any") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    // Anything can be assigned to any (but requires cast by default)
    CompatResult const r = type_compat_check(&f.checker, type_any(&f.types), type_int(&f.types));
    REQUIRE((r.level) == (COMPAT_SUBTYPE));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_assignable_never") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    // Never can be assigned to anything (bottom type)
    REQUIRE_UNARY(type_compat_assignable(&f.checker, type_int(&f.types), type_never(&f.types)));
    REQUIRE_UNARY(type_compat_assignable(&f.checker, type_string(&f.types), type_never(&f.types)));

    fixture_destroy(&f);

}

// ============================================================================
// Subtype Tests
// ============================================================================

TEST_CASE("type_compat_subtype_primitives") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    // Same type is subtype of itself
    REQUIRE_UNARY(type_compat_is_subtype(&f.checker, type_int(&f.types), type_int(&f.types)));

    // Int is subtype of float (with widening enabled)
    REQUIRE_UNARY(type_compat_is_subtype(&f.checker, type_float(&f.types), type_int(&f.types)));

    // Float is not subtype of int
    REQUIRE_FALSE(type_compat_is_subtype(&f.checker, type_int(&f.types), type_float(&f.types)));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_subtype_never_any") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    // Never is subtype of everything
    REQUIRE_UNARY(type_compat_is_subtype(&f.checker, type_int(&f.types), type_never(&f.types)));
    REQUIRE_UNARY(type_compat_is_subtype(&f.checker, type_any(&f.types), type_never(&f.types)));

    // Everything is subtype of any
    REQUIRE_UNARY(type_compat_is_subtype(&f.checker, type_any(&f.types), type_int(&f.types)));
    REQUIRE_UNARY(type_compat_is_subtype(&f.checker, type_any(&f.types), type_string(&f.types)));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_subtype_nullable") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    Type const* nullable_int = type_nullable(&f.types, type_int(&f.types));

    // T is subtype of T?
    REQUIRE_UNARY(type_compat_is_subtype(&f.checker, nullable_int, type_int(&f.types)));

    // null is subtype of T?
    REQUIRE_UNARY(type_compat_is_subtype(&f.checker, nullable_int, type_null(&f.types)));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_subtype_arrays") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    Type const* int_arr = type_array(&f.types, type_int(&f.types), -1);
    Type const* float_arr = type_array(&f.types, type_float(&f.types), -1);

    // [int] is subtype of [float] (covariance with widening)
    REQUIRE_UNARY(type_compat_is_subtype(&f.checker, float_arr, int_arr));

    fixture_destroy(&f);

}

// ============================================================================
// Coercion Tests
// ============================================================================

TEST_CASE("type_compat_coercion_int_to_float") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    CoercionKind const c =
        type_compat_get_coercion(&f.checker, type_float(&f.types), type_int(&f.types));
    REQUIRE((c) == (COERCE_INT_TO_FLOAT));
    REQUIRE_UNARY(type_compat_coercion_safe(c));
    REQUIRE_FALSE(type_compat_coercion_requires_cast(c));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_coercion_float_to_int") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    CoercionKind const c =
        type_compat_get_coercion(&f.checker, type_int(&f.types), type_float(&f.types));
    REQUIRE((c) == (COERCE_FLOAT_TO_INT));
    REQUIRE_FALSE(type_compat_coercion_safe(c));
    REQUIRE_UNARY(type_compat_coercion_requires_cast(c));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_coercion_to_nullable") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    Type const* nullable_int = type_nullable(&f.types, type_int(&f.types));

    CoercionKind const c1 = type_compat_get_coercion(&f.checker, nullable_int, type_null(&f.types));
    REQUIRE((c1) == (COERCE_NULL_TO_NULLABLE));

    CoercionKind const c2 = type_compat_get_coercion(&f.checker, nullable_int, type_int(&f.types));
    REQUIRE((c2) == (COERCE_TO_NULLABLE));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_coercion_names") {
    REQUIRE_UNARY(strcmp(type_compat_coercion_name(COERCE_NONE), "none") == 0);
    REQUIRE_UNARY(strcmp(type_compat_coercion_name(COERCE_INT_TO_FLOAT), "int_to_float") == 0);
    REQUIRE_UNARY(strcmp(type_compat_coercion_name(COERCE_FLOAT_TO_INT), "float_to_int") == 0);

}

// ============================================================================
// Castability Tests
// ============================================================================

TEST_CASE("type_compat_castable_float_to_int") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    // Float can be cast to int (even though not implicitly assignable)
    REQUIRE_UNARY(type_compat_castable(&f.checker, type_int(&f.types), type_float(&f.types)));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_castable_from_any") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    // Any can be cast to anything
    REQUIRE_UNARY(type_compat_castable(&f.checker, type_int(&f.types), type_any(&f.types)));
    REQUIRE_UNARY(type_compat_castable(&f.checker, type_string(&f.types), type_any(&f.types)));

    fixture_destroy(&f);

}

// ============================================================================
// Join/Meet Tests (Type Lattice)
// ============================================================================

TEST_CASE("type_compat_join_same_type") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    Type const* result = type_compat_join(&f.checker, type_int(&f.types), type_int(&f.types));
    REQUIRE_UNARY(type_compat_equal(result, type_int(&f.types)));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_join_numeric") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    // Join of int and float is float
    Type const* result = type_compat_join(&f.checker, type_int(&f.types), type_float(&f.types));
    REQUIRE_UNARY(type_compat_equal(result, type_float(&f.types)));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_join_with_null") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    // Join of null and T is T?
    Type const* result = type_compat_join(&f.checker, type_null(&f.types), type_int(&f.types));
    REQUIRE_UNARY(type_is_nullable(result));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_join_with_never") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    // Join of never and T is T
    Type const* result = type_compat_join(&f.checker, type_never(&f.types), type_int(&f.types));
    REQUIRE_UNARY(type_compat_equal(result, type_int(&f.types)));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_join_with_any") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    // Join of any and T is any
    Type const* result = type_compat_join(&f.checker, type_any(&f.types), type_int(&f.types));
    REQUIRE_UNARY(type_compat_equal(result, type_any(&f.types)));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_join_arrays") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    Type const* int_arr = type_array(&f.types, type_int(&f.types), -1);
    Type const* float_arr = type_array(&f.types, type_float(&f.types), -1);

    // Join of [int] and [float] is [float]
    Type const* result = type_compat_join(&f.checker, int_arr, float_arr);
    REQUIRE_UNARY(type_is_array(result));
    REQUIRE_UNARY(type_compat_equal(type_array_element(result), type_float(&f.types)));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_meet_numeric") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    // Meet of int and float is int (narrower)
    Type const* result = type_compat_meet(&f.checker, type_int(&f.types), type_float(&f.types));
    REQUIRE_UNARY(type_compat_equal(result, type_int(&f.types)));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_meet_with_any") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    // Meet of any and T is T
    Type const* result = type_compat_meet(&f.checker, type_any(&f.types), type_int(&f.types));
    REQUIRE_UNARY(type_compat_equal(result, type_int(&f.types)));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_common_type") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    Type* types[] = {type_int(&f.types), type_float(&f.types), type_int(&f.types)};
    Type const* result = type_compat_common(&f.checker, types, 3);
    REQUIRE_UNARY(type_compat_equal(result, type_float(&f.types)));

    fixture_destroy(&f);

}

// ============================================================================
// Compound Type Compatibility Tests
// ============================================================================

TEST_CASE("type_compat_array_compat") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    Type const* int_arr = type_array(&f.types, type_int(&f.types), -1);
    Type const* int_arr2 = type_array(&f.types, type_int(&f.types), -1);
    Type const* float_arr = type_array(&f.types, type_float(&f.types), -1);

    // Same element type
    CompatResult const r1 = type_compat_check_array(&f.checker, int_arr, int_arr2);
    REQUIRE((r1.level) == (COMPAT_EXACT));

    // Int to float element
    CompatResult const r2 = type_compat_check_array(&f.checker, float_arr, int_arr);
    REQUIRE((r2.level) != (COMPAT_NONE));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_function_compat") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    Type* params1[] = {type_int(&f.types)};
    Type const* fn1 = type_function(&f.types, params1, 1, type_string(&f.types), false);
    Type const* fn2 = type_function(&f.types, params1, 1, type_string(&f.types), false);

    CompatResult const r = type_compat_check_function(&f.checker, fn1, fn2);
    REQUIRE((r.level) == (COMPAT_SUBTYPE));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_struct_compat_nominal") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    TypeField fields[] = {{"x", 1, type_int(&f.types), false, false}};
    Type const* s1 = type_struct(&f.types, "Point", 5, fields, 1);
    Type const* s2 = type_struct(&f.types, "Point", 5, fields, 1);
    Type const* s3 = type_struct(&f.types, "Vector", 6, fields, 1);

    // Same name = compatible
    CompatResult const r1 = type_compat_check_struct(&f.checker, s1, s2);
    REQUIRE((r1.level) == (COMPAT_EXACT));

    // Different name = incompatible (nominal typing)
    CompatResult const r2 = type_compat_check_struct(&f.checker, s1, s3);
    REQUIRE((r2.level) == (COMPAT_NONE));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_struct_compat_structural") {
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
    REQUIRE((r.level) == (COMPAT_SUBTYPE));
    REQUIRE((r.coercion) == (COERCE_STRUCT_WIDEN));

    type_compat_destroy(&checker);
    type_context_destroy(&types);
    arena_destroy_contents(&arena);

}

// ============================================================================
// Type Category Tests
// ============================================================================

TEST_CASE("type_compat_is_arithmetic") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    REQUIRE_UNARY(type_compat_is_arithmetic(type_int(&f.types)));
    REQUIRE_UNARY(type_compat_is_arithmetic(type_float(&f.types)));
    REQUIRE_FALSE(type_compat_is_arithmetic(type_string(&f.types)));
    REQUIRE_FALSE(type_compat_is_arithmetic(type_bool(&f.types)));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_is_comparable") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    REQUIRE_UNARY(type_compat_is_comparable(type_int(&f.types)));
    REQUIRE_UNARY(type_compat_is_comparable(type_float(&f.types)));
    REQUIRE_UNARY(type_compat_is_comparable(type_string(&f.types)));
    REQUIRE_FALSE(type_compat_is_comparable(type_bool(&f.types)));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_is_equatable") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    REQUIRE_UNARY(type_compat_is_equatable(type_int(&f.types)));
    REQUIRE_UNARY(type_compat_is_equatable(type_bool(&f.types)));
    REQUIRE_UNARY(type_compat_is_equatable(type_string(&f.types)));
    REQUIRE_UNARY(type_compat_is_equatable(type_null(&f.types)));
    REQUIRE_FALSE(type_compat_is_equatable(type_void(&f.types)));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_is_indexable") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    Type const* arr = type_array(&f.types, type_int(&f.types), -1);

    REQUIRE_UNARY(type_compat_is_indexable(arr));
    REQUIRE_UNARY(type_compat_is_indexable(type_string(&f.types)));
    REQUIRE_FALSE(type_compat_is_indexable(type_int(&f.types)));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_is_callable") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    Type const* fn = type_function(&f.types, nullptr, 0, type_void(&f.types), false);

    REQUIRE_UNARY(type_compat_is_callable(fn));
    REQUIRE_FALSE(type_compat_is_callable(type_int(&f.types)));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_is_hashable") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    REQUIRE_UNARY(type_compat_is_hashable(type_int(&f.types)));
    REQUIRE_UNARY(type_compat_is_hashable(type_string(&f.types)));
    REQUIRE_UNARY(type_compat_is_hashable(type_bool(&f.types)));
    REQUIRE_FALSE(type_compat_is_hashable(type_array(&f.types, type_int(&f.types), -1)));

    fixture_destroy(&f);

}

// ============================================================================
// Binary Operation Tests
// ============================================================================

TEST_CASE("type_compat_binary_arithmetic") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    Type* result;

    // int + int = int
    CompatResult const r1 = type_compat_check_binary_op(&f.checker, TOKEN_PLUS, type_int(&f.types),
                                                        type_int(&f.types), &result);
    REQUIRE((r1.level) != (COMPAT_NONE));
    REQUIRE_UNARY(type_compat_equal(result, type_int(&f.types)));

    // int + float = float
    CompatResult const r2 = type_compat_check_binary_op(&f.checker, TOKEN_PLUS, type_int(&f.types),
                                                        type_float(&f.types), &result);
    REQUIRE((r2.level) != (COMPAT_NONE));
    REQUIRE_UNARY(type_compat_equal(result, type_float(&f.types)));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_binary_string_concat") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    Type* result;

    // string + string = string
    CompatResult const r = type_compat_check_binary_op(
        &f.checker, TOKEN_PLUS, type_string(&f.types), type_string(&f.types), &result);
    REQUIRE((r.level) != (COMPAT_NONE));
    REQUIRE_UNARY(type_compat_equal(result, type_string(&f.types)));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_binary_comparison") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    Type* result;

    // int < int = bool
    CompatResult const r = type_compat_check_binary_op(&f.checker, TOKEN_LESS, type_int(&f.types),
                                                       type_int(&f.types), &result);
    REQUIRE((r.level) != (COMPAT_NONE));
    REQUIRE_UNARY(type_compat_equal(result, type_bool(&f.types)));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_binary_logical") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    Type* result;

    // bool && bool = bool
    CompatResult const r = type_compat_check_binary_op(&f.checker, TOKEN_AND, type_bool(&f.types),
                                                       type_bool(&f.types), &result);
    REQUIRE((r.level) != (COMPAT_NONE));
    REQUIRE_UNARY(type_compat_equal(result, type_bool(&f.types)));

    // int && int = error
    CompatResult const r2 = type_compat_check_binary_op(&f.checker, TOKEN_AND, type_int(&f.types),
                                                        type_int(&f.types), &result);
    REQUIRE((r2.level) == (COMPAT_NONE));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_binary_bitwise") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    Type* result;

    // int | int = int
    CompatResult const r = type_compat_check_binary_op(&f.checker, TOKEN_BIT_OR, type_int(&f.types),
                                                       type_int(&f.types), &result);
    REQUIRE((r.level) != (COMPAT_NONE));
    REQUIRE_UNARY(type_compat_equal(result, type_int(&f.types)));

    // float | float = error (bitwise requires int)
    CompatResult const r2 = type_compat_check_binary_op(
        &f.checker, TOKEN_BIT_OR, type_float(&f.types), type_float(&f.types), &result);
    REQUIRE((r2.level) == (COMPAT_NONE));

    fixture_destroy(&f);

}

// ============================================================================
// Unary Operation Tests
// ============================================================================

TEST_CASE("type_compat_unary_negation") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    Type* result;

    // -int = int
    CompatResult const r1 =
        type_compat_check_unary_op(&f.checker, TOKEN_MINUS, type_int(&f.types), &result);
    REQUIRE((r1.level) != (COMPAT_NONE));
    REQUIRE_UNARY(type_compat_equal(result, type_int(&f.types)));

    // -float = float
    CompatResult const r2 =
        type_compat_check_unary_op(&f.checker, TOKEN_MINUS, type_float(&f.types), &result);
    REQUIRE((r2.level) != (COMPAT_NONE));
    REQUIRE_UNARY(type_compat_equal(result, type_float(&f.types)));

    // -string = error
    CompatResult const r3 =
        type_compat_check_unary_op(&f.checker, TOKEN_MINUS, type_string(&f.types), &result);
    REQUIRE((r3.level) == (COMPAT_NONE));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_unary_logical_not") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    Type* result;

    // !bool = bool
    CompatResult const r =
        type_compat_check_unary_op(&f.checker, TOKEN_NOT, type_bool(&f.types), &result);
    REQUIRE((r.level) != (COMPAT_NONE));
    REQUIRE_UNARY(type_compat_equal(result, type_bool(&f.types)));

    // !int = error
    CompatResult const r2 =
        type_compat_check_unary_op(&f.checker, TOKEN_NOT, type_int(&f.types), &result);
    REQUIRE((r2.level) == (COMPAT_NONE));

    fixture_destroy(&f);

}

// ============================================================================
// Context-Specific Tests
// ============================================================================

TEST_CASE("type_compat_context_comparison") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    // In comparison context, int and float can be compared
    CompatResult const r = type_compat_check_context(&f.checker, type_int(&f.types),
                                                     type_float(&f.types), COMPAT_CTX_COMPARISON);
    REQUIRE((r.level) != (COMPAT_NONE));

    fixture_destroy(&f);

}

TEST_CASE("type_compat_context_equality_null") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    Type const* nullable_int = type_nullable(&f.types, type_int(&f.types));

    // In equality context, null can equal nullable
    CompatResult const r = type_compat_check_context(&f.checker, type_null(&f.types), nullable_int,
                                                     COMPAT_CTX_EQUALITY);
    REQUIRE((r.level) != (COMPAT_NONE));

    fixture_destroy(&f);

}

// ============================================================================
// Statistics Tests
// ============================================================================

TEST_CASE("type_compat_stats_tracking") {
    TestFixture f;
    REQUIRE_UNARY(fixture_init(&f));

    REQUIRE((f.checker.checks_performed) == (0));

    type_compat_check(&f.checker, type_int(&f.types), type_int(&f.types));
    REQUIRE((f.checker.checks_performed) == (1));
    REQUIRE((f.checker.compatible_count) == (1));

    type_compat_check(&f.checker, type_float(&f.types), type_int(&f.types));
    REQUIRE((f.checker.checks_performed) == (2));
    REQUIRE((f.checker.coercions_applied) == (1));

    type_compat_reset_stats(&f.checker);
    REQUIRE((f.checker.checks_performed) == (0));

    fixture_destroy(&f);

}

// ============================================================================
// Utility Tests
// ============================================================================

TEST_CASE("type_compat_level_names") {
    REQUIRE_UNARY(strcmp(type_compat_level_name(COMPAT_NONE), "incompatible") == 0);
    REQUIRE_UNARY(strcmp(type_compat_level_name(COMPAT_EXACT), "exact") == 0);
    REQUIRE_UNARY(strcmp(type_compat_level_name(COMPAT_SUBTYPE), "subtype") == 0);

}

TEST_CASE("type_compat_context_names") {
    REQUIRE_UNARY(strcmp(type_compat_context_name(COMPAT_CTX_ASSIGNMENT), "assignment") == 0);
    REQUIRE_UNARY(strcmp(type_compat_context_name(COMPAT_CTX_RETURN), "return") == 0);
    REQUIRE_UNARY(strcmp(type_compat_context_name(COMPAT_CTX_CAST), "cast") == 0);

}

TEST_CASE("type_compat_result_constructors") {
    CompatResult const ok = type_compat_result_ok(COMPAT_EXACT, COERCE_NONE);
    REQUIRE((ok.level) == (COMPAT_EXACT));
    REQUIRE((ok.coercion) == (COERCE_NONE));
    REQUIRE_FALSE(ok.requires_cast);
    REQUIRE((ok.reason) == (nullptr));

    CompatResult const err = type_compat_result_error("test error");
    REQUIRE((err.level) == (COMPAT_NONE));
    REQUIRE_UNARY(strcmp(err.reason, "test error") == 0);


}

// ============================================================================
// Main
// ============================================================================

} // namespace

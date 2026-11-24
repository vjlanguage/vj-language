#include "doctest/doctest.h"
#include "vj/preprocessor.hpp"
#include "vj/arena.hpp"
#include <cstring>
#include <cstdio>

// Helper to create arena and preprocessor
static Preprocessor* create_preprocessor() {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024); // 1MB
    Preprocessor* pp = preprocessor_create(arena);
    return pp;
}

static void destroy_preprocessor(Preprocessor* pp) {
    Arena* arena = pp->arena;
    preprocessor_destroy(pp);
    arena_destroy(arena);
}

// Test basic macro definition and retrieval
TEST_CASE("preprocessor_define_and_get") {
    Preprocessor* pp = create_preprocessor();

    REQUIRE_MESSAGE(preprocessor_define(pp, "FOO", "42"), "Failed to define macro");
    REQUIRE_MESSAGE(preprocessor_is_defined(pp, "FOO"), "Macro should be defined");

    const char* value = preprocessor_get_macro(pp, "FOO");
    REQUIRE_MESSAGE(value != nullptr, "Macro value should not be nullptr");
    REQUIRE_MESSAGE(std::strcmp(value, "42") == 0, "Macro value mismatch");

    destroy_preprocessor(pp);
}

// Test macro redefinition (should fail)
TEST_CASE("preprocessor_redefine_fails") {
    Preprocessor* pp = create_preprocessor();

    REQUIRE_MESSAGE(preprocessor_define(pp, "FOO", "42"), "Failed to define macro");
    REQUIRE_MESSAGE(!preprocessor_define(pp, "FOO", "43"), "Redefinition should fail");

    const char* value = preprocessor_get_macro(pp, "FOO");
    REQUIRE_MESSAGE(std::strcmp(value, "42") == 0, "Original macro value should be preserved");

    destroy_preprocessor(pp);
}

// Test macro undefinition
TEST_CASE("preprocessor_undef_test") {
    Preprocessor* pp = create_preprocessor();

    REQUIRE_MESSAGE(preprocessor_define(pp, "FOO", "42"), "Failed to define macro");
    REQUIRE_MESSAGE(preprocessor_is_defined(pp, "FOO"), "Macro should be defined");

    preprocessor_undef(pp, "FOO");
    REQUIRE_MESSAGE(!preprocessor_is_defined(pp, "FOO"), "Macro should be undefined");
    REQUIRE_MESSAGE(preprocessor_get_macro(pp, "FOO") == nullptr,
                    "Undefined macro should return nullptr");

    destroy_preprocessor(pp);
}

// Test simple macro expansion
TEST_CASE("preprocessor_expand_simple") {
    Preprocessor* pp = create_preprocessor();

    preprocessor_define(pp, "FOO", "42");

    const char* result = preprocessor_expand(pp, "FOO");
    REQUIRE_MESSAGE(result != nullptr, "Expansion result should not be nullptr");
    REQUIRE_MESSAGE(std::strcmp(result, "42") == 0, "Macro expansion failed");

    destroy_preprocessor(pp);
}

// Test #if with true condition
TEST_CASE("preprocessor_if_true") {
    Preprocessor* pp = create_preprocessor();

    REQUIRE_MESSAGE(preprocessor_process_if(pp, "1"), "Failed to process #if");
    REQUIRE_MESSAGE(!preprocessor_is_skipping(pp), "Should not be skipping");
    preprocessor_process_endif(pp);

    destroy_preprocessor(pp);
}

// Test #if with false condition
TEST_CASE("preprocessor_if_false") {
    Preprocessor* pp = create_preprocessor();

    REQUIRE_MESSAGE(preprocessor_process_if(pp, "0"), "Failed to process #if");
    REQUIRE_MESSAGE(preprocessor_is_skipping(pp), "Should be skipping");
    preprocessor_process_endif(pp);

    destroy_preprocessor(pp);
}

// Test #if #else with false condition
TEST_CASE("preprocessor_if_else") {
    Preprocessor* pp = create_preprocessor();

    preprocessor_process_if(pp, "0");
    REQUIRE_MESSAGE(preprocessor_is_skipping(pp), "Should be skipping after false #if");

    REQUIRE_MESSAGE(preprocessor_process_else(pp), "Failed to process #else");
    REQUIRE_MESSAGE(!preprocessor_is_skipping(pp), "Should not be skipping after #else");
    preprocessor_process_endif(pp);

    destroy_preprocessor(pp);
}

// Test #if #elif #else
TEST_CASE("preprocessor_if_elif_else") {
    Preprocessor* pp = create_preprocessor();

    // #if 0 -> skip
    preprocessor_process_if(pp, "0");
    REQUIRE_MESSAGE(preprocessor_is_skipping(pp), "Should be skipping after false #if");

    // #elif 1 -> don't skip
    REQUIRE_MESSAGE(preprocessor_process_elif(pp, "1"), "Failed to process #elif");
    REQUIRE_MESSAGE(!preprocessor_is_skipping(pp), "Should not be skipping after true #elif");

    preprocessor_process_endif(pp);

    destroy_preprocessor(pp);
}

// Test nested #if
TEST_CASE("preprocessor_nested_if") {
    Preprocessor* pp = create_preprocessor();

    // Outer #if 1 -> don't skip
    preprocessor_process_if(pp, "1");
    REQUIRE_MESSAGE(!preprocessor_is_skipping(pp), "Should not be skipping outer #if");

    // Inner #if 1 -> don't skip
    preprocessor_process_if(pp, "1");
    REQUIRE_MESSAGE(!preprocessor_is_skipping(pp), "Should not be skipping inner #if");

    // Close inner
    preprocessor_process_endif(pp);
    REQUIRE_MESSAGE(!preprocessor_is_skipping(pp), "Should not be skipping after inner #endif");

    // Close outer
    preprocessor_process_endif(pp);

    destroy_preprocessor(pp);
}

// Test defined() operator
TEST_CASE("preprocessor_defined_operator") {
    Preprocessor* pp = create_preprocessor();

    preprocessor_define(pp, "FOO", "1");

    // #if defined(FOO)
    REQUIRE_MESSAGE(preprocessor_process_if(pp, "defined(FOO)"), "Failed to process #if defined");
    REQUIRE_MESSAGE(!preprocessor_is_skipping(pp), "Should not be skipping with defined macro");
    preprocessor_process_endif(pp);

    destroy_preprocessor(pp);
}

// Test predefined macros
TEST_CASE("preprocessor_predefined_macros") {
    Preprocessor* pp = create_preprocessor();
    const char* filename = "test.vj";

    preprocessor_add_predefined_macros(pp, filename);

    // Check __FILE__
    REQUIRE_MESSAGE(preprocessor_is_defined(pp, "__FILE__"), "__FILE__ should be defined");

    // Check __LINE__
    REQUIRE_MESSAGE(preprocessor_is_defined(pp, "__LINE__"), "__LINE__ should be defined");

    // Check __DATE__
    REQUIRE_MESSAGE(preprocessor_is_defined(pp, "__DATE__"), "__DATE__ should be defined");

    // Check __TIME__
    REQUIRE_MESSAGE(preprocessor_is_defined(pp, "__TIME__"), "__TIME__ should be defined");

    // Check platform macros (at least one should be defined)
    bool const has_platform = preprocessor_is_defined(pp, "VJ_LINUX") ||
                              preprocessor_is_defined(pp, "VJ_MACOS") ||
                              preprocessor_is_defined(pp, "VJ_WINDOWS");
    REQUIRE_MESSAGE(has_platform, "At least one platform macro should be defined");

    destroy_preprocessor(pp);
}

// Test error: #elif without #if
TEST_CASE("preprocessor_elif_without_if") {
    Preprocessor* pp = create_preprocessor();

    REQUIRE_MESSAGE(!preprocessor_process_elif(pp, "1"), "#elif without #if should fail");

    destroy_preprocessor(pp);
}

// Test error: #else without #if
TEST_CASE("preprocessor_else_without_if") {
    Preprocessor* pp = create_preprocessor();

    REQUIRE_MESSAGE(!preprocessor_process_else(pp), "#else without #if should fail");

    destroy_preprocessor(pp);
}

// Test error: #endif without #if
TEST_CASE("preprocessor_endif_without_if") {
    Preprocessor* pp = create_preprocessor();

    REQUIRE_MESSAGE(!preprocessor_process_endif(pp), "#endif without #if should fail");

    destroy_preprocessor(pp);
}

// Test function-like macro with one parameter
TEST_CASE("preprocessor_function_macro_single_param") {
    Preprocessor* pp = create_preprocessor();

    // Define a function-like macro: #define DOUBLE(x) ((x) * 2)
    const char* params[] = {"x"};
    preprocessor_define_function(pp, "DOUBLE", "((x) * 2)", params, 1, false);

    const char* result = preprocessor_expand(pp, "DOUBLE(5)");
    REQUIRE_MESSAGE(result != nullptr, "Expansion result should not be nullptr");
    REQUIRE_MESSAGE(std::strcmp(result, "((5) * 2)") == 0, "Function-like macro expansion failed");

    destroy_preprocessor(pp);
}

// Test function-like macro with two parameters
TEST_CASE("preprocessor_function_macro_two_params") {
    Preprocessor* pp = create_preprocessor();

    // Define: #define MAX(a, b) ((a) > (b) ? (a) : (b))
    const char* params[] = {"a", "b"};
    preprocessor_define_function(pp, "MAX", "((a) > (b) ? (a) : (b))", params, 2, false);

    const char* result = preprocessor_expand(pp, "MAX(10, 20)");
    REQUIRE_MESSAGE(result != nullptr, "Expansion result should not be nullptr");
    REQUIRE_MESSAGE(std::strcmp(result, "((10) > (20) ? (10) : (20))") == 0,
                    "MAX macro expansion failed");

    destroy_preprocessor(pp);
}

// Test function-like macro with three parameters
TEST_CASE("preprocessor_function_macro_three_params") {
    Preprocessor* pp = create_preprocessor();

    // Define: #define CLAMP(x, min, max) ((x) < (min) ? (min) : ((x) > (max) ? (max) : (x)))
    const char* params[] = {"x", "min", "max"};
    preprocessor_define_function(pp, "CLAMP", "((x) < (min) ? (min) : ((x) > (max) ? (max) : (x)))",
                                params, 3, false);

    const char* result = preprocessor_expand(pp, "CLAMP(val, 0, 100)");
    REQUIRE_MESSAGE(result != nullptr, "Expansion result should not be nullptr");
    REQUIRE_MESSAGE(std::strcmp(result, "((val) < (0) ? (0) : ((val) > (100) ? (100) : (val)))") == 0,
                    "CLAMP macro expansion failed");

    destroy_preprocessor(pp);
}

// Test function-like macro without invocation (no parentheses)
TEST_CASE("preprocessor_function_macro_no_invocation") {
    Preprocessor* pp = create_preprocessor();

    // Define: #define SQUARE(x) ((x) * (x))
    const char* params[] = {"x"};
    preprocessor_define_function(pp, "SQUARE", "((x) * (x))", params, 1, false);

    // Use without parentheses - should not expand
    const char* result = preprocessor_expand(pp, "SQUARE");
    REQUIRE_MESSAGE(result != nullptr, "Expansion result should not be nullptr");
    REQUIRE_MESSAGE(std::strcmp(result, "SQUARE") == 0,
                    "Function-like macro should not expand without ()");

    destroy_preprocessor(pp);
}

// Test function-like macro with expression arguments
TEST_CASE("preprocessor_function_macro_expression_args") {
    Preprocessor* pp = create_preprocessor();

    // Define: #define ADD(a, b) ((a) + (b))
    const char* params[] = {"a", "b"};
    preprocessor_define_function(pp, "ADD", "((a) + (b))", params, 2, false);

    const char* result = preprocessor_expand(pp, "ADD(1 + 2, 3 * 4)");
    REQUIRE_MESSAGE(result != nullptr, "Expansion result should not be nullptr");
    REQUIRE_MESSAGE(std::strcmp(result, "((1 + 2) + (3 * 4))") == 0, "Expression arguments failed");

    destroy_preprocessor(pp);
}

// Test function-like macro with nested parentheses in arguments
TEST_CASE("preprocessor_function_macro_nested_parens") {
    Preprocessor* pp = create_preprocessor();

    // Define: #define CALL(f, x) f(x)
    const char* params[] = {"f", "x"};
    preprocessor_define_function(pp, "CALL", "f(x)", params, 2, false);

    const char* result = preprocessor_expand(pp, "CALL(foo, (a, b))");
    REQUIRE_MESSAGE(result != nullptr, "Expansion result should not be nullptr");
    REQUIRE_MESSAGE(std::strcmp(result, "foo((a, b))") == 0, "Nested parentheses in arguments failed");

    destroy_preprocessor(pp);
}

TEST_CASE("preprocessor_macro_table_grows_and_rehashes") {
    Preprocessor* pp = create_preprocessor();
    char name[64];
    char value[32];

    for (int i = 0; i < 512; i++) {
        snprintf(name, sizeof(name), "CAPACITY_MACRO_%d", i);
        snprintf(value, sizeof(value), "%d", i);
        REQUIRE_MESSAGE(preprocessor_define(pp, name, value), "Macro insertion should grow the table");
    }

    REQUIRE_MESSAGE(pp->macro_count == 512, "All capacity-boundary macros should be retained");
    REQUIRE_MESSAGE(pp->macro_capacity > 128, "Macro table should grow beyond its initial capacity");

    for (int i = 0; i < 512; i++) {
        snprintf(name, sizeof(name), "CAPACITY_MACRO_%d", i);
        snprintf(value, sizeof(value), "%d", i);
        REQUIRE_MESSAGE(preprocessor_is_defined(pp, name),
                        "Grown-table macro should remain discoverable");
        REQUIRE_MESSAGE(std::strcmp(preprocessor_get_macro(pp, name), value) == 0,
                        "Grown-table macro value should remain intact");
    }

    // Deleting a cluster head must not hide entries that were linearly probed after it.
    preprocessor_undef(pp, "CAPACITY_MACRO_100");
    REQUIRE_MESSAGE(!preprocessor_is_defined(pp, "CAPACITY_MACRO_100"),
                    "Undefined macro should be absent after rehash");
    for (int i = 0; i < 512; i++) {
        if (i == 100) continue;
        snprintf(name, sizeof(name), "CAPACITY_MACRO_%d", i);
        REQUIRE_MESSAGE(preprocessor_is_defined(pp, name),
                        "Undefining one macro must not hide other macros");
    }

    destroy_preprocessor(pp);
}

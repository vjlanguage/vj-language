#include "../test.h"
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
TEST(preprocessor_define_and_get) {
    Preprocessor* pp = create_preprocessor();
    
    ASSERT(preprocessor_define(pp, "FOO", "42"), "Failed to define macro");
    ASSERT(preprocessor_is_defined(pp, "FOO"), "Macro should be defined");
    
    const char* value = preprocessor_get_macro(pp, "FOO");
    ASSERT(value != nullptr, "Macro value should not be nullptr");
    ASSERT_STR_EQ(value, "42", "Macro value mismatch");
    
    printf(COLOR_GREEN "PASSED" COLOR_RESET "\n");
    test_stats.passed++;
    destroy_preprocessor(pp);
}

// Test macro redefinition (should fail)
TEST(preprocessor_redefine_fails) {
    Preprocessor* pp = create_preprocessor();
    
    ASSERT(preprocessor_define(pp, "FOO", "42"), "Failed to define macro");
    ASSERT(!preprocessor_define(pp, "FOO", "43"), "Redefinition should fail");
    
    const char* value = preprocessor_get_macro(pp, "FOO");
    ASSERT_STR_EQ(value, "42", "Original macro value should be preserved");
    
    printf(COLOR_GREEN "PASSED" COLOR_RESET "\n");
    test_stats.passed++;
    destroy_preprocessor(pp);
}

// Test macro undefinition
TEST(preprocessor_undef_test) {
    Preprocessor* pp = create_preprocessor();
    
    ASSERT(preprocessor_define(pp, "FOO", "42"), "Failed to define macro");
    ASSERT(preprocessor_is_defined(pp, "FOO"), "Macro should be defined");
    
    preprocessor_undef(pp, "FOO");
    ASSERT(!preprocessor_is_defined(pp, "FOO"), "Macro should be undefined");
    ASSERT(preprocessor_get_macro(pp, "FOO") == nullptr, "Undefined macro should return nullptr");
    
    printf(COLOR_GREEN "PASSED" COLOR_RESET "\n");
    test_stats.passed++;
    destroy_preprocessor(pp);
}

// Test simple macro expansion
TEST(preprocessor_expand_simple) {
    Preprocessor* pp = create_preprocessor();
    
    preprocessor_define(pp, "FOO", "42");
    
    const char* result = preprocessor_expand(pp, "FOO");
    ASSERT(result != nullptr, "Expansion result should not be nullptr");
    ASSERT_STR_EQ(result, "42", "Macro expansion failed");
    
    printf(COLOR_GREEN "PASSED" COLOR_RESET "\n");
    test_stats.passed++;
    destroy_preprocessor(pp);
}

// Test #if with true condition
TEST(preprocessor_if_true) {
    Preprocessor* pp = create_preprocessor();
    
    ASSERT(preprocessor_process_if(pp, "1"), "Failed to process #if");
    ASSERT(!preprocessor_is_skipping(pp), "Should not be skipping");
    preprocessor_process_endif(pp);
    
    printf(COLOR_GREEN "PASSED" COLOR_RESET "\n");
    test_stats.passed++;
    destroy_preprocessor(pp);
}

// Test #if with false condition
TEST(preprocessor_if_false) {
    Preprocessor* pp = create_preprocessor();
    
    ASSERT(preprocessor_process_if(pp, "0"), "Failed to process #if");
    ASSERT(preprocessor_is_skipping(pp), "Should be skipping");
    preprocessor_process_endif(pp);
    
    printf(COLOR_GREEN "PASSED" COLOR_RESET "\n");
    test_stats.passed++;
    destroy_preprocessor(pp);
}

// Test #if #else with false condition
TEST(preprocessor_if_else) {
    Preprocessor* pp = create_preprocessor();
    
    preprocessor_process_if(pp, "0");
    ASSERT(preprocessor_is_skipping(pp), "Should be skipping after false #if");
    
    ASSERT(preprocessor_process_else(pp), "Failed to process #else");
    ASSERT(!preprocessor_is_skipping(pp), "Should not be skipping after #else");
    preprocessor_process_endif(pp);
    
    printf(COLOR_GREEN "PASSED" COLOR_RESET "\n");
    test_stats.passed++;
    destroy_preprocessor(pp);
}

// Test #if #elif #else
TEST(preprocessor_if_elif_else) {
    Preprocessor* pp = create_preprocessor();
    
    // #if 0 -> skip
    preprocessor_process_if(pp, "0");
    ASSERT(preprocessor_is_skipping(pp), "Should be skipping after false #if");
    
    // #elif 1 -> don't skip
    ASSERT(preprocessor_process_elif(pp, "1"), "Failed to process #elif");
    ASSERT(!preprocessor_is_skipping(pp), "Should not be skipping after true #elif");
    
    preprocessor_process_endif(pp);
    
    printf(COLOR_GREEN "PASSED" COLOR_RESET "\n");
    test_stats.passed++;
    destroy_preprocessor(pp);
}

// Test nested #if
TEST(preprocessor_nested_if) {
    Preprocessor* pp = create_preprocessor();
    
    // Outer #if 1 -> don't skip
    preprocessor_process_if(pp, "1");
    ASSERT(!preprocessor_is_skipping(pp), "Should not be skipping outer #if");
    
    // Inner #if 1 -> don't skip
    preprocessor_process_if(pp, "1");
    ASSERT(!preprocessor_is_skipping(pp), "Should not be skipping inner #if");
    
    // Close inner
    preprocessor_process_endif(pp);
    ASSERT(!preprocessor_is_skipping(pp), "Should not be skipping after inner #endif");
    
    // Close outer
    preprocessor_process_endif(pp);
    
    printf(COLOR_GREEN "PASSED" COLOR_RESET "\n");
    test_stats.passed++;
    destroy_preprocessor(pp);
}

// Test defined() operator
TEST(preprocessor_defined_operator) {
    Preprocessor* pp = create_preprocessor();
    
    preprocessor_define(pp, "FOO", "1");
    
    // #if defined(FOO)
    ASSERT(preprocessor_process_if(pp, "defined(FOO)"), "Failed to process #if defined");
    ASSERT(!preprocessor_is_skipping(pp), "Should not be skipping with defined macro");
    preprocessor_process_endif(pp);
    
    printf(COLOR_GREEN "PASSED" COLOR_RESET "\n");
    test_stats.passed++;
    destroy_preprocessor(pp);
}

// Test predefined macros
TEST(preprocessor_predefined_macros) {
    Preprocessor* pp = create_preprocessor();
    const char* filename = "test.vj";
    
    preprocessor_add_predefined_macros(pp, filename);
    
    // Check __FILE__
    ASSERT(preprocessor_is_defined(pp, "__FILE__"), "__FILE__ should be defined");
    
    // Check __LINE__
    ASSERT(preprocessor_is_defined(pp, "__LINE__"), "__LINE__ should be defined");
    
    // Check __DATE__
    ASSERT(preprocessor_is_defined(pp, "__DATE__"), "__DATE__ should be defined");
    
    // Check __TIME__
    ASSERT(preprocessor_is_defined(pp, "__TIME__"), "__TIME__ should be defined");
    
    // Check platform macros (at least one should be defined)
    bool const has_platform = preprocessor_is_defined(pp, "VJ_LINUX") ||
                              preprocessor_is_defined(pp, "VJ_MACOS") ||
                              preprocessor_is_defined(pp, "VJ_WINDOWS");
    ASSERT(has_platform, "At least one platform macro should be defined");
    
    printf(COLOR_GREEN "PASSED" COLOR_RESET "\n");
    test_stats.passed++;
    destroy_preprocessor(pp);
}

// Test error: #elif without #if
TEST(preprocessor_elif_without_if) {
    Preprocessor* pp = create_preprocessor();
    
    ASSERT(!preprocessor_process_elif(pp, "1"), "#elif without #if should fail");
    
    printf(COLOR_GREEN "PASSED" COLOR_RESET "\n");
    test_stats.passed++;
    destroy_preprocessor(pp);
}

// Test error: #else without #if
TEST(preprocessor_else_without_if) {
    Preprocessor* pp = create_preprocessor();
    
    ASSERT(!preprocessor_process_else(pp), "#else without #if should fail");
    
    printf(COLOR_GREEN "PASSED" COLOR_RESET "\n");
    test_stats.passed++;
    destroy_preprocessor(pp);
}

// Test error: #endif without #if
TEST(preprocessor_endif_without_if) {
    Preprocessor* pp = create_preprocessor();
    
    ASSERT(!preprocessor_process_endif(pp), "#endif without #if should fail");
    
    printf(COLOR_GREEN "PASSED" COLOR_RESET "\n");
    test_stats.passed++;
    destroy_preprocessor(pp);
}

// Test function-like macro with one parameter
TEST(preprocessor_function_macro_single_param) {
    Preprocessor* pp = create_preprocessor();
    
    // Define a function-like macro: #define DOUBLE(x) ((x) * 2)
    const char* params[] = {"x"};
    preprocessor_define_function(pp, "DOUBLE", "((x) * 2)", params, 1, false);
    
    const char* result = preprocessor_expand(pp, "DOUBLE(5)");
    ASSERT(result != nullptr, "Expansion result should not be nullptr");
    ASSERT_STR_EQ(result, "((5) * 2)", "Function-like macro expansion failed");
    
    printf(COLOR_GREEN "PASSED" COLOR_RESET "\n");
    test_stats.passed++;
    destroy_preprocessor(pp);
}

// Test function-like macro with two parameters
TEST(preprocessor_function_macro_two_params) {
    Preprocessor* pp = create_preprocessor();
    
    // Define: #define MAX(a, b) ((a) > (b) ? (a) : (b))
    const char* params[] = {"a", "b"};
    preprocessor_define_function(pp, "MAX", "((a) > (b) ? (a) : (b))", params, 2, false);
    
    const char* result = preprocessor_expand(pp, "MAX(10, 20)");
    ASSERT(result != nullptr, "Expansion result should not be nullptr");
    ASSERT_STR_EQ(result, "((10) > (20) ? (10) : (20))", "MAX macro expansion failed");
    
    printf(COLOR_GREEN "PASSED" COLOR_RESET "\n");
    test_stats.passed++;
    destroy_preprocessor(pp);
}

// Test function-like macro with three parameters
TEST(preprocessor_function_macro_three_params) {
    Preprocessor* pp = create_preprocessor();
    
    // Define: #define CLAMP(x, min, max) ((x) < (min) ? (min) : ((x) > (max) ? (max) : (x)))
    const char* params[] = {"x", "min", "max"};
    preprocessor_define_function(pp, "CLAMP", "((x) < (min) ? (min) : ((x) > (max) ? (max) : (x)))", 
                                params, 3, false);
    
    const char* result = preprocessor_expand(pp, "CLAMP(val, 0, 100)");
    ASSERT(result != nullptr, "Expansion result should not be nullptr");
    ASSERT_STR_EQ(result, "((val) < (0) ? (0) : ((val) > (100) ? (100) : (val)))", 
                  "CLAMP macro expansion failed");
    
    printf(COLOR_GREEN "PASSED" COLOR_RESET "\n");
    test_stats.passed++;
    destroy_preprocessor(pp);
}

// Test function-like macro without invocation (no parentheses)
TEST(preprocessor_function_macro_no_invocation) {
    Preprocessor* pp = create_preprocessor();
    
    // Define: #define SQUARE(x) ((x) * (x))
    const char* params[] = {"x"};
    preprocessor_define_function(pp, "SQUARE", "((x) * (x))", params, 1, false);
    
    // Use without parentheses - should not expand
    const char* result = preprocessor_expand(pp, "SQUARE");
    ASSERT(result != nullptr, "Expansion result should not be nullptr");
    ASSERT_STR_EQ(result, "SQUARE", "Function-like macro should not expand without ()");
    
    printf(COLOR_GREEN "PASSED" COLOR_RESET "\n");
    test_stats.passed++;
    destroy_preprocessor(pp);
}

// Test function-like macro with expression arguments
TEST(preprocessor_function_macro_expression_args) {
    Preprocessor* pp = create_preprocessor();
    
    // Define: #define ADD(a, b) ((a) + (b))
    const char* params[] = {"a", "b"};
    preprocessor_define_function(pp, "ADD", "((a) + (b))", params, 2, false);
    
    const char* result = preprocessor_expand(pp, "ADD(1 + 2, 3 * 4)");
    ASSERT(result != nullptr, "Expansion result should not be nullptr");
    ASSERT_STR_EQ(result, "((1 + 2) + (3 * 4))", "Expression arguments failed");
    
    printf(COLOR_GREEN "PASSED" COLOR_RESET "\n");
    test_stats.passed++;
    destroy_preprocessor(pp);
}

// Test function-like macro with nested parentheses in arguments
TEST(preprocessor_function_macro_nested_parens) {
    Preprocessor* pp = create_preprocessor();
    
    // Define: #define CALL(f, x) f(x)
    const char* params[] = {"f", "x"};
    preprocessor_define_function(pp, "CALL", "f(x)", params, 2, false);
    
    const char* result = preprocessor_expand(pp, "CALL(foo, (a, b))");
    ASSERT(result != nullptr, "Expansion result should not be nullptr");
    ASSERT_STR_EQ(result, "foo((a, b))", "Nested parentheses in arguments failed");
    
    printf(COLOR_GREEN "PASSED" COLOR_RESET "\n");
    test_stats.passed++;
    destroy_preprocessor(pp);
}

TEST(preprocessor_macro_table_grows_and_rehashes) {
    Preprocessor* pp = create_preprocessor();
    char name[64];
    char value[32];

    for (int i = 0; i < 512; i++) {
        snprintf(name, sizeof(name), "CAPACITY_MACRO_%d", i);
        snprintf(value, sizeof(value), "%d", i);
        ASSERT(preprocessor_define(pp, name, value), "Macro insertion should grow the table");
    }

    ASSERT(pp->macro_count == 512, "All capacity-boundary macros should be retained");
    ASSERT(pp->macro_capacity > 128, "Macro table should grow beyond its initial capacity");

    for (int i = 0; i < 512; i++) {
        snprintf(name, sizeof(name), "CAPACITY_MACRO_%d", i);
        snprintf(value, sizeof(value), "%d", i);
        ASSERT(preprocessor_is_defined(pp, name), "Grown-table macro should remain discoverable");
        ASSERT_STR_EQ(preprocessor_get_macro(pp, name), value,
                      "Grown-table macro value should remain intact");
    }

    // Deleting a cluster head must not hide entries that were linearly probed after it.
    preprocessor_undef(pp, "CAPACITY_MACRO_100");
    ASSERT(!preprocessor_is_defined(pp, "CAPACITY_MACRO_100"),
           "Undefined macro should be absent after rehash");
    for (int i = 0; i < 512; i++) {
        if (i == 100) continue;
        snprintf(name, sizeof(name), "CAPACITY_MACRO_%d", i);
        ASSERT(preprocessor_is_defined(pp, name),
               "Undefining one macro must not hide other macros");
    }

    printf(COLOR_GREEN "PASSED" COLOR_RESET "\n");
    test_stats.passed++;
    destroy_preprocessor(pp);
}

int main() {
    printf("Running Preprocessor Tests\n");
    printf("==========================\n\n");
    
    preprocessor_define_and_get_runner();
    preprocessor_redefine_fails_runner();
    preprocessor_undef_test_runner();
    preprocessor_expand_simple_runner();
    preprocessor_if_true_runner();
    preprocessor_if_false_runner();
    preprocessor_if_else_runner();
    preprocessor_if_elif_else_runner();
    preprocessor_nested_if_runner();
    preprocessor_defined_operator_runner();
    preprocessor_predefined_macros_runner();
    preprocessor_elif_without_if_runner();
    preprocessor_else_without_if_runner();
    preprocessor_endif_without_if_runner();
    preprocessor_function_macro_single_param_runner();
    preprocessor_function_macro_two_params_runner();
    preprocessor_function_macro_three_params_runner();
    preprocessor_function_macro_no_invocation_runner();
    preprocessor_function_macro_expression_args_runner();
    preprocessor_function_macro_nested_parens_runner();
    preprocessor_macro_table_grows_and_rehashes_runner();
    
    printf("\n==========================\n");
    printf("Results: %d/%d tests passed\n", test_stats.passed, test_stats.total);
    
    if (test_stats.failed > 0) {
        printf(COLOR_RED "%d tests failed" COLOR_RESET "\n", test_stats.failed);
        return 1;
    }
    
    return 0;
}

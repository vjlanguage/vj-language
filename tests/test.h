// Test framework for vjlanguage
#ifndef VJ_TEST_H
#define VJ_TEST_H

#include <stdio.h>
#include <stdbool.h>
#include <string.h>

// Test statistics
typedef struct {
    int total;
    int passed;
    int failed;
} TestStats;

static TestStats test_stats = {0, 0, 0};

// Color codes
#define COLOR_GREEN "\033[0;32m"
#define COLOR_RED "\033[0;31m"
#define COLOR_YELLOW "\033[0;33m"
#define COLOR_RESET "\033[0m"

// Test macros
#define VJ_TEST_MAYBE_UNUSED [[maybe_unused]]

#define TEST(name) \
    static void name(void); \
    VJ_TEST_MAYBE_UNUSED static void name##_runner(void) { \
        int const before_failed = test_stats.failed; \
        printf("  Testing: %s ... ", #name); \
        fflush(stdout); \
        test_stats.total++; \
        name(); \
        if (test_stats.failed == before_failed) { \
            test_stats.passed++; \
            printf(COLOR_GREEN "PASS" COLOR_RESET "\n"); \
        } \
    } \
    VJ_TEST_MAYBE_UNUSED static void name(void)

#define ASSERT(condition, message) \
    do { \
        if (!(condition)) { /* NOLINT(readability-simplify-boolean-expr): the assertion macro intentionally negates the caller's complete test predicate. */ \
            printf(COLOR_RED "FAIL" COLOR_RESET "\n"); \
            printf("    Assertion failed: %s\n", message); \
            printf("    at %s:%d\n", __FILE__, __LINE__); \
            test_stats.failed++; \
            return; \
        } \
    } while(0)

#define ASSERT_EQ(actual, expected, message) \
    ASSERT((actual) == (expected), message)

#define ASSERT_STR_EQ(actual, expected, message) \
    ASSERT(strcmp(actual, expected) == 0, message)

// Simple test macros for standalone tests
#define TEST_ASSERT(condition, message) \
    do { \
        if (!(condition)) { /* NOLINT(readability-simplify-boolean-expr): the assertion macro intentionally negates the caller's complete test predicate. */ \
            printf(COLOR_RED "FAIL" COLOR_RESET ": %s\n", message); \
            printf("    at %s:%d\n", __FILE__, __LINE__); \
            test_stats.failed++; \
            test_stats.total++; \
            return; \
        } \
    } while(0)

#define TEST_BEGIN() \
    do { \
        test_stats.total = 0; \
        test_stats.passed = 0; \
        test_stats.failed = 0; \
        printf("Running tests...\n"); \
    } while(0)

#define TEST_RUN(test_func) \
    do { \
        int const before_total = test_stats.total; \
        int const before_failed = test_stats.failed; \
        test_func(); \
        if (test_stats.failed == before_failed) { \
            test_stats.passed++; \
            if (test_stats.total == before_total) test_stats.total++; \
            printf(COLOR_GREEN "." COLOR_RESET); \
            fflush(stdout); \
        } \
    } while(0)

#define TEST_END() \
    do { \
        printf("\n" COLOR_YELLOW "Results: %d total, %d passed, %d failed" COLOR_RESET "\n", \
               test_stats.total, test_stats.passed, test_stats.failed); \
        if (test_stats.failed > 0) { \
            printf(COLOR_RED "FAILED\n" COLOR_RESET); \
            return 1; \
        } \
        printf(COLOR_GREEN "PASS\n" COLOR_RESET); \
        return 0; \
    } while(0)

#define ASSERT_MEM_EQ(actual, expected, len, message) \
    ASSERT(memcmp(actual, expected, len) == 0, message)

#define TEST_PASS() \
    do { \
        printf(COLOR_GREEN "PASS" COLOR_RESET "\n"); \
        test_stats.passed++; \
        return; \
    } while(0)

#define RUN_TEST(name) name##_runner()

#define TEST_SUITE_BEGIN(suite_name) \
    printf("\n" COLOR_YELLOW "Test Suite: %s" COLOR_RESET "\n", suite_name); \
    test_stats.total = 0; \
    test_stats.passed = 0; \
    test_stats.failed = 0;

#define TEST_SUITE_END() \
    printf("\n" COLOR_YELLOW "Results: " COLOR_RESET); \
    printf("%d total, ", test_stats.total); \
    printf(COLOR_GREEN "%d passed" COLOR_RESET ", ", test_stats.passed); \
    printf(COLOR_RED "%d failed" COLOR_RESET "\n", test_stats.failed); \
    return test_stats.failed;

#endif // VJ_TEST_H

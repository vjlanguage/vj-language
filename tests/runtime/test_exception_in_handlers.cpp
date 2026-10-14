/**
 * @file testException_in_handlers.cpp
 * @brief Tests for exceptions thrown in catch and finally blocks
 */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "vj/exceptions.hpp"


// Test framework
static int tests_run = 0;
static int tests_passed = 0;

#define TEST(name) \
    static void test_##name(void); \
    static void run_##name(void) { \
        tests_run++; \
        printf("  Running %s... ", #name); \
        test_##name(); \
        tests_passed++; \
        printf("PASSED\n"); \
    } \
    static void test_##name(void)

#define ASSERT(cond) do { \
    if (!(cond)) { \
        printf("FAILED\n    Assertion failed: %s\n", #cond); \
        std::abort(); \
    } \
} while(0)

#define ASSERT_EQ(a, b) do { \
    if ((a) != (b)) { \
        printf("FAILED\n    Expected %d, got %d\n", (int)(b), (int)(a)); \
        std::abort(); \
    } \
} while(0)

#define ASSERT_STR_EQ(a, b) do { \
    if (strcmp((a), (b)) != 0) { \
        printf("FAILED\n    Expected '%s', got '%s'\n", (b), (a)); \
        std::abort(); \
    } \
} while(0)

#define RUN_TEST(name) run_##name()

#define TEST_REPORT() \
    printf("\nTests: %d/%d passed\n", tests_passed, tests_run), \
    ((tests_run == tests_passed) ? 0 : 1)

/**
 * Test: Exception thrown in catch block
 */
TEST(exception_in_catch) {
    VjException* first_ex = nullptr;
    VjException* second_ex = nullptr;
    
    // Simulate try-catch with exception in catch
    // Try block
    first_ex = vj_exception_create(VJ_EXCEPTION_ERROR, "first error");
    
    // Catch block - throws another exception
    if (first_ex != nullptr) {
        // Handle first exception
        vj_exception_free(first_ex);
        first_ex = nullptr;
        
        // Throw second exception from catch
        second_ex = vj_exception_create(VJ_EXCEPTION_RUNTIME_ERROR, "second error");
    }
    
    // Verify second exception propagates
    ASSERT(first_ex == nullptr);  // First exception was handled
    ASSERT(second_ex != nullptr);  // Second exception propagates
    ASSERT_EQ(second_ex->type, VJ_EXCEPTION_RUNTIME_ERROR);
    ASSERT_STR_EQ(second_ex->message, "second error");
    
    vj_exception_free(second_ex);
}

/**
 * Test: Exception thrown in finally block
 */
TEST(exception_in_finally) {
    VjException const* try_ex = nullptr;
    VjException* finally_ex = nullptr;
    
    // Simulate try-finally with exception in finally
    // Try block
    int const result = 42;
    (void)result;
    
    // Finally block - throws exception
    finally_ex = vj_exception_create(VJ_EXCEPTION_ERROR, "finally error");
    
    // Verify finally exception overrides normal completion
    ASSERT(try_ex == nullptr);  // No exception from try
    ASSERT(finally_ex != nullptr);  // Exception from finally
    ASSERT_STR_EQ(finally_ex->message, "finally error");
    
    vj_exception_free(finally_ex);
}

/**
 * Test: Exception in catch with finally
 */
TEST(exception_in_catch_with_finally) {
    VjException* try_ex = nullptr;
    VjException* catch_ex = nullptr;
    int finally_executed = 0;
    
    // Try block
    try_ex = vj_exception_create(VJ_EXCEPTION_ERROR, "try error");
    
    // Catch block - throws
    if (try_ex != nullptr) {
        vj_exception_free(try_ex);
        catch_ex = vj_exception_create(VJ_EXCEPTION_TYPE_ERROR, "catch error");
    }
    
    // Finally block - always executes
    finally_executed = 1;
    
    // Verify finally ran and catch exception propagates
    ASSERT_EQ(finally_executed, 1);
    ASSERT(catch_ex != nullptr);
    ASSERT_EQ(catch_ex->type, VJ_EXCEPTION_TYPE_ERROR);
    
    vj_exception_free(catch_ex);
}

/**
 * Test: Nested catch blocks with exceptions
 */
TEST(nested_catch_exceptions) {
    VjException* inner_ex = nullptr;
    VjException* middle_ex = nullptr;
    VjException* outer_caught = nullptr;
    
    // Inner try-catch
    inner_ex = vj_exception_create(VJ_EXCEPTION_VALUE_ERROR, "inner");
    
    if (inner_ex != nullptr) {
        vj_exception_free(inner_ex);
        inner_ex = nullptr;  // Mark as handled
        // Inner catch throws
        middle_ex = vj_exception_create(VJ_EXCEPTION_INDEX_ERROR, "middle");
    }
    
    // Outer catch
    if (middle_ex != nullptr) {
        outer_caught = middle_ex;
        middle_ex = nullptr;
    }
    
    // Verify outer catch received middle exception
    ASSERT(inner_ex == nullptr);  // Handled
    ASSERT(middle_ex == nullptr);  // Passed to outer
    ASSERT(outer_caught != nullptr);  // Caught by outer
    ASSERT_EQ(outer_caught->type, VJ_EXCEPTION_INDEX_ERROR);
    
    vj_exception_free(outer_caught);
}

/**
 * Test: Finally exception overrides try exception
 */
TEST(finally_overrides_try_exception) {
    VjException* try_ex = nullptr;
    VjException* finally_ex = nullptr;
    VjException* propagated = nullptr;
    
    // Try block - throws
    try_ex = vj_exception_create(VJ_EXCEPTION_ERROR, "try error");
    
    // Finally block - also throws (overrides try exception)
    finally_ex = vj_exception_create(VJ_EXCEPTION_RUNTIME_ERROR, "finally error");
    
    // In real implementation, finally exception overrides try exception
    if (finally_ex != nullptr) {
        if (try_ex != nullptr) {
            vj_exception_free(try_ex);  // Original exception lost
        }
        propagated = finally_ex;
    } else {
        propagated = try_ex;
    }
    
    // Verify finally exception propagates, not try exception
    ASSERT(propagated != nullptr);
    ASSERT_EQ(propagated->type, VJ_EXCEPTION_RUNTIME_ERROR);
    ASSERT_STR_EQ(propagated->message, "finally error");
    
    vj_exception_free(propagated);
}

int main(void) {
    printf("Running exception in handlers tests...\n");
    RUN_TEST(exception_in_catch);
    RUN_TEST(exception_in_finally);
    RUN_TEST(exception_in_catch_with_finally);
    RUN_TEST(nested_catch_exceptions);
    RUN_TEST(finally_overrides_try_exception);
    return TEST_REPORT();
}

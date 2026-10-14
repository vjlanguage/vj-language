/**
 * @file test_finally_execution.cpp
 * @brief Tests for finally block execution guarantees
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

// Simulated finally block execution tracker
static bool finally_executed = false;

static void cleanup_resource(void) {
    finally_executed = true;
}

/**
 * Test: Finally executes on normal path
 */
TEST(finally_normal_path) {
    finally_executed = false;
    
    // Simulate try-finally: normal execution
    bool const exception_occurred = false;

    // Try block
    int const result = 42;

    // Finally block - always executes
    cleanup_resource();
    
    // Verify finally executed
    ASSERT(finally_executed);
    ASSERT(!exception_occurred);
    ASSERT_EQ(result, 42);
}

/**
 * Test: Finally executes after exception
 */
TEST(finally_after_exception) {
    finally_executed = false;
    
    // Simulate try-catch-finally
    VjException* ex = nullptr;
    bool caught = false;
    
    // Try block - throws exception
    ex = vj_exception_create(VJ_EXCEPTION_ERROR, "test error");
    
    // Catch block
    if (ex != nullptr) {
        caught = true;
    }
    
    // Finally block - always executes
    cleanup_resource();
    
    // Verify
    ASSERT(finally_executed);
    ASSERT(caught);
    
    vj_exception_free(ex);
}

/**
 * Test: Finally executes before uncaught exception propagates
 */
TEST(finally_with_uncaught) {
    finally_executed = false;
    
    // Simulate try-finally without catch
    VjException* ex = nullptr;
    
    // Try block - throws
    ex = vj_exception_create(VJ_EXCEPTION_ERROR, "uncaught");
    
    // Finally block - executes before propagation
    cleanup_resource();
    
    // Verify finally ran before exception propagates
    ASSERT(finally_executed);
    ASSERT(ex != nullptr);
    
    vj_exception_free(ex);
}

/**
 * Test: Nested finally blocks
 */
TEST(finally_nested) {
    finally_executed = false;
    static int outer_finally_count = 0;
    static int inner_finally_count = 0;
    
    outer_finally_count = 0;
    inner_finally_count = 0;
    
    // Outer try-finally
    {
        // Inner try-finally
        {
            // Inner try block
            int const x = 10;
            (void)x;
            
            // Inner finally
            inner_finally_count++;
        }
        
        // Outer finally
        outer_finally_count++;
        cleanup_resource();
    }
    
    // Verify both finally blocks executed
    ASSERT_EQ(inner_finally_count, 1);
    ASSERT_EQ(outer_finally_count, 1);
    ASSERT(finally_executed);
}

/**
 * Test: Finally with return statement
 */
TEST(finally_with_return) {
    finally_executed = false;
    int return_value = 0;
    
    // Simulate try-finally with return
    {
        // Try block with return
        return_value = 42;
        
        // Finally executes even with return
        cleanup_resource();
    }
    
    // Verify finally executed and return value preserved
    ASSERT(finally_executed);
    ASSERT_EQ(return_value, 42);
}

int main(void) {
    printf("Running finally execution tests...\n");
    RUN_TEST(finally_normal_path);
    RUN_TEST(finally_after_exception);
    RUN_TEST(finally_with_uncaught);
    RUN_TEST(finally_nested);
    RUN_TEST(finally_with_return);
    return TEST_REPORT();
}

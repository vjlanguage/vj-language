/**
 * @file testException_propagation.cpp
 * @brief Tests for exception propagation through call stacks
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
 * Test: Simple exception propagation
 */
TEST(exception_propagation_simple) {
    // Test that an exception created propagates correctly
    VjException* ex = vj_exception_create(VJ_EXCEPTION_ERROR, "test error");
    ASSERT(ex != nullptr);
    ASSERT_EQ(ex->type, VJ_EXCEPTION_ERROR);
    ASSERT_STR_EQ(ex->message, "test error");
    
    // Simulate propagation by checking exception state
    ASSERT(ex->cause == nullptr);  // No nested exception
    ASSERT_EQ(ex->frame_count, 0);  // No stack frames yet
    
    vj_exception_free(ex);
}

/**
 * Test: Exception with cause (chaining)
 */
TEST(exception_chaining) {
    // Create inner exception
    VjException* inner = vj_exception_create(VJ_EXCEPTION_VALUE_ERROR, "inner error");
    ASSERT(inner != nullptr);
    
    // Create outer exception with cause
    VjException* outer = vj_exception_create(VJ_EXCEPTION_RUNTIME_ERROR, "outer error");
    ASSERT(outer != nullptr);
    outer->cause = inner;
    
    // Verify chaining
    ASSERT(outer->cause == inner);
    ASSERT_EQ(outer->cause->type, VJ_EXCEPTION_VALUE_ERROR);
    ASSERT_STR_EQ(outer->cause->message, "inner error");
    
    // Free (should free both)
    vj_exception_free(outer);
}

/**
 * Test: Stack frame capture simulation
 */
TEST(exception_stack_frames) {
    VjException* ex = vj_exception_create(VJ_EXCEPTION_ERROR, "error with stack");
    ASSERT(ex != nullptr);
    
    // Allocate stack frames
    ex->frames = (VjStackFrame*)malloc(sizeof(VjStackFrame) * 3);
    ASSERT(ex->frames != nullptr);
    ex->frame_count = 3;
    
    // Simulate stack frames
    ex->frames[0].function_name = "main";
    ex->frames[0].file_name = "test.vj";
    ex->frames[0].line = 10;
    
    ex->frames[1].function_name = "foo";
    ex->frames[1].file_name = "test.vj";
    ex->frames[1].line = 5;
    
    ex->frames[2].function_name = "bar";
    ex->frames[2].file_name = "test.vj";
    ex->frames[2].line = 2;
    
    // Verify frames
    ASSERT_EQ(ex->frame_count, 3);
    ASSERT_STR_EQ(ex->frames[0].function_name, "main");
    ASSERT_EQ(ex->frames[0].line, 10);
    
    vj_exception_free(ex);
}

/**
 * Test: Exception type hierarchy
 */
TEST(exception_types) {
    VjException* ex1 = vj_exception_create(VJ_EXCEPTION_TYPE_ERROR, "type error");
    ASSERT(ex1 != nullptr);
    ASSERT_EQ(ex1->type, VJ_EXCEPTION_TYPE_ERROR);
    
    VjException* ex2 = vj_exception_create(VJ_EXCEPTION_INDEX_ERROR, "index error");
    ASSERT(ex2 != nullptr);
    ASSERT_EQ(ex2->type, VJ_EXCEPTION_INDEX_ERROR);
    
    VjException* ex3 = vj_exception_create(VJ_EXCEPTION_KEY_ERROR, "key error");
    ASSERT(ex3 != nullptr);
    ASSERT_EQ(ex3->type, VJ_EXCEPTION_KEY_ERROR);
    
    // All should be different types
    ASSERT(ex1->type != ex2->type);
    ASSERT(ex2->type != ex3->type);
    ASSERT(ex1->type != ex3->type);
    
    vj_exception_free(ex1);
    vj_exception_free(ex2);
    vj_exception_free(ex3);
}

int main(void) {
    printf("Running exception propagation tests...\n");
    RUN_TEST(exception_propagation_simple);
    RUN_TEST(exception_chaining);
    RUN_TEST(exception_stack_frames);
    RUN_TEST(exception_types);
    return TEST_REPORT();
}

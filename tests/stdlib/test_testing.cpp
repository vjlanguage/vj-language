/**
 * @file test_testing.cpp
 * @brief Tests for VJ Testing Framework
 */

#include <cstdint>
#include <cstdio>
#include "test.h"
#include "vj/testing.hpp"
#include "vj/testing_view.hpp"

#include <cstring>


// ============================================================================
// Sample Test Functions for Testing
// ============================================================================

static void sample_passing_test(VjTestContext* ctx) {
    VJ_ASSERT(ctx, 1 == 1);
    VJ_ASSERT_EQ(ctx, 42, 42);
}

static void sample_failing_test(VjTestContext* ctx) {
    VJ_ASSERT(ctx, 1 == 0);
}

static void sample_skipping_test(VjTestContext* ctx) {
    vj_test_skip(ctx, "Skipped for testing");
}

static int setup_counter = 0;
static int teardown_counter = 0;

static void sample_setup(VjTestContext* ctx) {
    (void)ctx;
    setup_counter++;
}

static void sample_teardown(VjTestContext* ctx) {
    (void)ctx;
    teardown_counter++;
}

// ============================================================================
// Test Suite Creation/Destruction Tests
// ============================================================================

TEST(test_suite_create) {
    vj::TestSuiteGuard suite(vj_test_suite_create("TestSuite"));
    ASSERT(static_cast<bool>(suite), "Suite should be created");
    TEST_PASS();
}

TEST(test_suite_add_tests) {
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    
    vj_test_suite_add(suite, "test1", sample_passing_test);
    vj_test_suite_add(suite, "test2", sample_passing_test);
    vj_test_suite_add(suite, "test3", sample_passing_test);
    
    ASSERT(vj_test_suite_count(suite) == 3, "Should have 3 tests");
    
    vj_test_suite_free(suite);
    TEST_PASS();
}

TEST(test_suite_add_with_description) {
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    
    vj_test_suite_add_with_desc(suite, "test1", "A sample test", sample_passing_test);
    
    ASSERT(vj_test_suite_count(suite) == 1, "Should have 1 test");
    
    vj_test_suite_free(suite);
    TEST_PASS();
}

TEST(test_suite_child_suites) {
    VjTestSuite* parent = vj_test_suite_create("Parent");
    VjTestSuite* child = vj_test_suite_create("Child");
    
    vj_test_suite_add(parent, "parent_test", sample_passing_test);
    vj_test_suite_add(child, "child_test1", sample_passing_test);
    vj_test_suite_add(child, "child_test2", sample_passing_test);
    
    vj_test_suite_add_child(parent, child);
    
    ASSERT(vj_test_suite_count(parent) == 3, "Should count child tests too");
    
    vj_test_suite_free(parent);
    TEST_PASS();
}

// ============================================================================
// Test Running Tests
// ============================================================================

TEST(test_run_passing_tests) {
    vj::TestSuiteGuard suite(vj_test_suite_create("TestSuite"));
    vj_test_suite_add(suite.get(), "pass1", sample_passing_test);
    vj_test_suite_add(suite.get(), "pass2", sample_passing_test);
    
    vj::TestResultsGuard results(vj_test_suite_run(suite.get()));
    ASSERT(static_cast<bool>(results), "Results should not be nullptr");

    vj::TestResultsView const view(results.get());
    vj::TestStatsView const stats = view.stats();
    ASSERT(view.count() == 2, "Should have 2 tests");
    ASSERT(stats.total() == 2, "Should report 2 tests");
    ASSERT(stats.passed() == 2, "All should pass");
    ASSERT(stats.failed() == 0, "None should fail");
    ASSERT(view.all_passed(), "All passed should be true");
    
    TEST_PASS();
}

TEST(test_run_failing_tests) {
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    vj_test_suite_add(suite, "fail", sample_failing_test);
    
    VjTestResults* results = vj_test_suite_run(suite);
    ASSERT(results != nullptr, "Results should not be nullptr");

    VjTestStats const stats = vj_test_results_stats(results);
    ASSERT(stats.total == 1, "Should have 1 test");
    ASSERT(stats.passed == 0, "None should pass");
    ASSERT(stats.failed == 1, "1 should fail");
    ASSERT(!vj_test_results_all_passed(results), "All passed should be false");
    
    vj_test_results_free(results);
    vj_test_suite_free(suite);
    TEST_PASS();
}

TEST(test_run_skipped_tests) {
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    vj_test_suite_add(suite, "skip", sample_skipping_test);
    
    VjTestResults* results = vj_test_suite_run(suite);
    ASSERT(results != nullptr, "Results should not be nullptr");

    VjTestStats const stats = vj_test_results_stats(results);
    ASSERT(stats.total == 1, "Should have 1 test");
    ASSERT(stats.skipped == 1, "1 should be skipped");
    
    vj_test_results_free(results);
    vj_test_suite_free(suite);
    TEST_PASS();
}

TEST(test_run_mixed_tests) {
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    vj_test_suite_add(suite, "pass", sample_passing_test);
    vj_test_suite_add(suite, "fail", sample_failing_test);
    vj_test_suite_add(suite, "skip", sample_skipping_test);
    
    VjTestResults* results = vj_test_suite_run(suite);
    ASSERT(results != nullptr, "Results should not be nullptr");

    VjTestStats const stats = vj_test_results_stats(results);
    ASSERT(stats.total == 3, "Should have 3 tests");
    ASSERT(stats.passed == 1, "1 should pass");
    ASSERT(stats.failed == 1, "1 should fail");
    ASSERT(stats.skipped == 1, "1 should be skipped");
    
    vj_test_results_free(results);
    vj_test_suite_free(suite);
    TEST_PASS();
}

// ============================================================================
// Fixtures Tests
// ============================================================================

TEST(test_fixtures_before_each) {
    setup_counter = 0;
    teardown_counter = 0;
    
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    vj_test_suite_set_before_each(suite, sample_setup);
    vj_test_suite_set_after_each(suite, sample_teardown);
    
    vj_test_suite_add(suite, "test1", sample_passing_test);
    vj_test_suite_add(suite, "test2", sample_passing_test);
    vj_test_suite_add(suite, "test3", sample_passing_test);
    
    VjTestResults* results = vj_test_suite_run(suite);
    
    ASSERT(setup_counter == 3, "Setup should be called 3 times");
    ASSERT(teardown_counter == 3, "Teardown should be called 3 times");
    
    vj_test_results_free(results);
    vj_test_suite_free(suite);
    TEST_PASS();
}

TEST(test_fixtures_setup_teardown) {
    setup_counter = 0;
    teardown_counter = 0;
    
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    vj_test_suite_set_setup(suite, sample_setup);
    vj_test_suite_set_teardown(suite, sample_teardown);
    
    vj_test_suite_add(suite, "test1", sample_passing_test);
    vj_test_suite_add(suite, "test2", sample_passing_test);
    
    VjTestResults* results = vj_test_suite_run(suite);
    
    ASSERT(setup_counter == 1, "Suite setup should be called once");
    ASSERT(teardown_counter == 1, "Suite teardown should be called once");
    
    vj_test_results_free(results);
    vj_test_suite_free(suite);
    TEST_PASS();
}

// ============================================================================
// Results Access Tests
// ============================================================================

TEST(test_results_access) {
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    vj_test_suite_add(suite, "test1", sample_passing_test);
    vj_test_suite_add(suite, "test2", sample_failing_test);
    
    VjTestResults* results = vj_test_suite_run(suite);
    
    ASSERT(vj_test_results_count(results) == 2, "Should have 2 results");
    
    const VjTestCaseInfo* info0 = vj_test_results_get(results, 0);
    ASSERT(info0 != nullptr, "First result should exist");
    ASSERT(strcmp(info0->name, "test1") == 0, "Name should match");
    ASSERT(info0->status == VJ_TEST_PASSED, "Should be passed");
    
    const VjTestCaseInfo* info1 = vj_test_results_get(results, 1);
    ASSERT(info1 != nullptr, "Second result should exist");
    ASSERT(strcmp(info1->name, "test2") == 0, "Name should match");
    ASSERT(info1->status == VJ_TEST_FAILED, "Should be failed");
    ASSERT(info1->failure_message != nullptr, "Should have failure message");
    
    const VjTestCaseInfo* invalid = vj_test_results_get(results, 99);
    ASSERT(invalid == nullptr, "Invalid index should return nullptr");
    
    vj_test_results_free(results);
    vj_test_suite_free(suite);
    TEST_PASS();
}

// ============================================================================
// Assertion Tests
// ============================================================================

static void assertion_eq_pass(VjTestContext* ctx) {
    VJ_ASSERT_EQ(ctx, 10, 10);
}

static void assertion_ne_pass(VjTestContext* ctx) {
    VJ_ASSERT_NE(ctx, 10, 20);
}

static void assertion_lt_pass(VjTestContext* ctx) {
    VJ_ASSERT_LT(ctx, 5, 10);
}

static void assertion_le_pass(VjTestContext* ctx) {
    VJ_ASSERT_LE(ctx, 5, 10);
    VJ_ASSERT_LE(ctx, 10, 10);
}

static void assertion_gt_pass(VjTestContext* ctx) {
    VJ_ASSERT_GT(ctx, 10, 5);
}

static void assertion_ge_pass(VjTestContext* ctx) {
    VJ_ASSERT_GE(ctx, 10, 5);
    VJ_ASSERT_GE(ctx, 10, 10);
}

TEST(test_assertion_comparisons) {
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    
    vj_test_suite_add(suite, "eq", assertion_eq_pass);
    vj_test_suite_add(suite, "ne", assertion_ne_pass);
    vj_test_suite_add(suite, "lt", assertion_lt_pass);
    vj_test_suite_add(suite, "le", assertion_le_pass);
    vj_test_suite_add(suite, "gt", assertion_gt_pass);
    vj_test_suite_add(suite, "ge", assertion_ge_pass);
    
    VjTestResults* results = vj_test_suite_run(suite);
    
    ASSERT(vj_test_results_all_passed(results), "All comparisons should pass");
    
    vj_test_results_free(results);
    vj_test_suite_free(suite);
    TEST_PASS();
}

static void assertion_null_pass(VjTestContext* ctx) {
    VJ_ASSERT_NULL(ctx, nullptr);
}

static void assertion_not_null_pass(VjTestContext* ctx) {
    int x = 5;
    VJ_ASSERT_NOT_NULL(ctx, &x);
}

TEST(test_assertion_null) {
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    
    vj_test_suite_add(suite, "null", assertion_null_pass);
    vj_test_suite_add(suite, "not_null", assertion_not_null_pass);
    
    VjTestResults* results = vj_test_suite_run(suite);
    
    ASSERT(vj_test_results_all_passed(results), "Null assertions should pass");
    
    vj_test_results_free(results);
    vj_test_suite_free(suite);
    TEST_PASS();
}

static void assertion_str_eq_pass(VjTestContext* ctx) {
    VJ_ASSERT_STR_EQ(ctx, "hello", "hello");
}

static void assertion_str_ne_pass(VjTestContext* ctx) {
    VJ_ASSERT_STR_NE(ctx, "hello", "world");
}

static void assertion_str_contains_pass(VjTestContext* ctx) {
    VJ_ASSERT_STR_CONTAINS(ctx, "hello world", "world");
}

static void assertion_str_starts_pass(VjTestContext* ctx) {
    VJ_ASSERT_STR_STARTS_WITH(ctx, "hello world", "hello");
}

static void assertion_str_ends_pass(VjTestContext* ctx) {
    VJ_ASSERT_STR_ENDS_WITH(ctx, "hello world", "world");
}

TEST(test_assertion_strings) {
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    
    vj_test_suite_add(suite, "str_eq", assertion_str_eq_pass);
    vj_test_suite_add(suite, "str_ne", assertion_str_ne_pass);
    vj_test_suite_add(suite, "str_contains", assertion_str_contains_pass);
    vj_test_suite_add(suite, "str_starts", assertion_str_starts_pass);
    vj_test_suite_add(suite, "str_ends", assertion_str_ends_pass);
    
    VjTestResults* results = vj_test_suite_run(suite);
    
    ASSERT(vj_test_results_all_passed(results), "String assertions should pass");
    
    vj_test_results_free(results);
    vj_test_suite_free(suite);
    TEST_PASS();
}

static void assertion_float_eq_pass(VjTestContext* ctx) {
    VJ_ASSERT_FLOAT_EQ(ctx, 3.14159, 3.14160, 0.001);
}

static void assertion_float_ne_pass(VjTestContext* ctx) {
    VJ_ASSERT_FLOAT_NE(ctx, 3.14, 2.71, 0.01);
}

TEST(test_assertion_floats) {
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    
    vj_test_suite_add(suite, "float_eq", assertion_float_eq_pass);
    vj_test_suite_add(suite, "float_ne", assertion_float_ne_pass);
    
    VjTestResults* results = vj_test_suite_run(suite);
    
    ASSERT(vj_test_results_all_passed(results), "Float assertions should pass");
    
    vj_test_results_free(results);
    vj_test_suite_free(suite);
    TEST_PASS();
}

static void assertion_mem_eq_pass(VjTestContext* ctx) {
    uint8_t a[] = {1, 2, 3, 4, 5};
    uint8_t b[] = {1, 2, 3, 4, 5};
    VJ_ASSERT_MEM_EQ(ctx, a, b, 5);
}

TEST(test_assertion_memory) {
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    
    vj_test_suite_add(suite, "mem_eq", assertion_mem_eq_pass);
    
    VjTestResults* results = vj_test_suite_run(suite);
    
    ASSERT(vj_test_results_all_passed(results), "Memory assertions should pass");
    
    vj_test_results_free(results);
    vj_test_suite_free(suite);
    TEST_PASS();
}

// ============================================================================
// Mock Tests
// ============================================================================

TEST(test_mock_create) {
    VjMock* mock = vj_mock_create("test_mock");
    ASSERT(mock != nullptr, "Mock should be created");
    
    vj_mock_free(mock);
    TEST_PASS();
}

TEST(test_mock_expect) {
    VjMock* mock = vj_mock_create("test_mock");
    
    VjMockCall* call = vj_mock_expect(mock, "my_function");
    ASSERT(call != nullptr, "Mock call should be created");
    
    vj_mock_with_int(call, 0, 42);
    vj_mock_returns_int(call, 100);
    
    vj_mock_free(mock);
    TEST_PASS();
}

TEST(test_mock_reset) {
    VjMock* mock = vj_mock_create("test_mock");
    
    vj_mock_expect(mock, "my_function");
    vj_mock_reset(mock);
    
    vj_mock_free(mock);
    TEST_PASS();
}

// ============================================================================
// Config Tests
// ============================================================================

TEST(test_config_default) {
    VjTestConfig const config = vj_test_config_default();

    ASSERT(config.verbose == false, "Default verbose should be false");
    ASSERT(config.fail_fast == false, "Default fail_fast should be false");
    ASSERT(config.shuffle == false, "Default shuffle should be false");
    ASSERT(config.parallel == false, "Default parallel should be false");
    
    TEST_PASS();
}

TEST(test_run_with_config) {
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    vj_test_suite_add(suite, "test1", sample_passing_test);
    
    VjTestConfig config = vj_test_config_default();
    config.verbose = true;
    
    VjTestResults* results = vj_test_suite_run_with_config(suite, &config);
    ASSERT(results != nullptr, "Results should not be nullptr");
    ASSERT(vj_test_results_all_passed(results), "Test should pass");
    
    vj_test_results_free(results);
    vj_test_suite_free(suite);
    TEST_PASS();
}

// ============================================================================
// Filter Tests
// ============================================================================

TEST(test_filter_exact) {
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    vj_test_suite_add(suite, "test_one", sample_passing_test);
    vj_test_suite_add(suite, "test_two", sample_passing_test);
    vj_test_suite_add(suite, "test_three", sample_passing_test);
    
    VjTestResults* results = vj_test_suite_run_filtered(suite, "test_one");
    
    ASSERT(vj_test_results_count(results) == 1, "Should match 1 test");
    
    vj_test_results_free(results);
    vj_test_suite_free(suite);
    TEST_PASS();
}

TEST(test_filter_wildcard) {
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    vj_test_suite_add(suite, "test_one", sample_passing_test);
    vj_test_suite_add(suite, "test_two", sample_passing_test);
    vj_test_suite_add(suite, "other", sample_passing_test);
    
    VjTestResults* results = vj_test_suite_run_filtered(suite, "test_*");
    
    ASSERT(vj_test_results_count(results) == 2, "Should match 2 tests");
    
    vj_test_results_free(results);
    vj_test_suite_free(suite);
    TEST_PASS();
}

// ============================================================================
// Export Tests
// ============================================================================

TEST(test_export_json) {
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    vj_test_suite_add(suite, "pass", sample_passing_test);
    vj_test_suite_add(suite, "fail", sample_failing_test);
    
    VjTestResults* results = vj_test_suite_run(suite);

    bool const ok = vj_test_results_export_json(results, "/tmp/test_results.json");
    ASSERT(ok, "Export should succeed");
    
    // Verify file exists
    FILE* f = fopen("/tmp/test_results.json", "r");
    ASSERT(f != nullptr, "Output file should exist");
    fclose(f);
    
    vj_test_results_free(results);
    vj_test_suite_free(suite);
    TEST_PASS();
}

TEST(test_export_junit) {
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    vj_test_suite_add(suite, "pass", sample_passing_test);
    vj_test_suite_add(suite, "fail", sample_failing_test);
    
    VjTestResults* results = vj_test_suite_run(suite);

    bool const ok = vj_test_results_export_junit(results, "/tmp/test_results.xml");
    ASSERT(ok, "Export should succeed");
    
    // Verify file exists
    FILE* f = fopen("/tmp/test_results.xml", "r");
    ASSERT(f != nullptr, "Output file should exist");
    fclose(f);
    
    vj_test_results_free(results);
    vj_test_suite_free(suite);
    TEST_PASS();
}

// ============================================================================
// Null Safety Tests
// ============================================================================

TEST(test_null_safety) {
    // These should not crash
    vj_test_suite_free(nullptr);
    vj_test_suite_add(nullptr, "test", sample_passing_test);
    vj_test_suite_set_setup(nullptr, sample_setup);
    
    ASSERT(vj_test_suite_count(nullptr) == 0, "nullptr suite count should be 0");
    ASSERT(vj_test_suite_run(nullptr) == nullptr, "nullptr suite run should return nullptr");
    
    vj_test_results_free(nullptr);
    ASSERT(!vj_test_results_all_passed(nullptr), "nullptr results should return false");
    
    vj_mock_free(nullptr);
    ASSERT(vj_mock_expect(nullptr, "func") == nullptr, "nullptr mock expect should return nullptr");
    
    TEST_PASS();
}

// ============================================================================
// Main
// ============================================================================

int main(void) {
    TEST_SUITE_BEGIN("VJ Testing Framework Tests")
    // Suite tests
    RUN_TEST(test_suite_create);
    RUN_TEST(test_suite_add_tests);
    RUN_TEST(test_suite_add_with_description);
    RUN_TEST(test_suite_child_suites);
    
    // Running tests
    RUN_TEST(test_run_passing_tests);
    RUN_TEST(test_run_failing_tests);
    RUN_TEST(test_run_skipped_tests);
    RUN_TEST(test_run_mixed_tests);
    
    // Fixtures
    RUN_TEST(test_fixtures_before_each);
    RUN_TEST(test_fixtures_setup_teardown);
    
    // Results
    RUN_TEST(test_results_access);
    
    // Assertions
    RUN_TEST(test_assertion_comparisons);
    RUN_TEST(test_assertion_null);
    RUN_TEST(test_assertion_strings);
    RUN_TEST(test_assertion_floats);
    RUN_TEST(test_assertion_memory);
    
    // Mocks
    RUN_TEST(test_mock_create);
    RUN_TEST(test_mock_expect);
    RUN_TEST(test_mock_reset);
    
    // Config
    RUN_TEST(test_config_default);
    RUN_TEST(test_run_with_config);
    
    // Filters
    RUN_TEST(test_filter_exact);
    RUN_TEST(test_filter_wildcard);
    
    // Export
    RUN_TEST(test_export_json);
    RUN_TEST(test_export_junit);
    
    // Safety
    RUN_TEST(test_null_safety);
    TEST_SUITE_END()
}

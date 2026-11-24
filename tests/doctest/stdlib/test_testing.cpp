/**
 * @file test_testing.cpp
 * @brief Tests for VJ Testing Framework
 */

#include <cstdint>
#include <cstdio>
#include "doctest/doctest.h"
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

TEST_CASE("suite create") {
    vj::TestSuiteGuard suite(vj_test_suite_create("TestSuite"));
    REQUIRE_MESSAGE((static_cast<bool>(suite)), "Suite should be created");
}

TEST_CASE("suite add tests") {
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    
    vj_test_suite_add(suite, "test1", sample_passing_test);
    vj_test_suite_add(suite, "test2", sample_passing_test);
    vj_test_suite_add(suite, "test3", sample_passing_test);
    
    REQUIRE_MESSAGE((vj_test_suite_count(suite) == 3), "Should have 3 tests");
    
    vj_test_suite_free(suite);
}

TEST_CASE("suite add with description") {
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    
    vj_test_suite_add_with_desc(suite, "test1", "A sample test", sample_passing_test);
    
    REQUIRE_MESSAGE((vj_test_suite_count(suite) == 1), "Should have 1 test");
    
    vj_test_suite_free(suite);
}

TEST_CASE("suite child suites") {
    VjTestSuite* parent = vj_test_suite_create("Parent");
    VjTestSuite* child = vj_test_suite_create("Child");
    
    vj_test_suite_add(parent, "parent_test", sample_passing_test);
    vj_test_suite_add(child, "child_test1", sample_passing_test);
    vj_test_suite_add(child, "child_test2", sample_passing_test);
    
    vj_test_suite_add_child(parent, child);
    
    REQUIRE_MESSAGE((vj_test_suite_count(parent) == 3), "Should count child tests too");
    
    vj_test_suite_free(parent);
}

// ============================================================================
// Test Running Tests
// ============================================================================

TEST_CASE("run passing tests") {
    vj::TestSuiteGuard suite(vj_test_suite_create("TestSuite"));
    vj_test_suite_add(suite.get(), "pass1", sample_passing_test);
    vj_test_suite_add(suite.get(), "pass2", sample_passing_test);
    
    vj::TestResultsGuard results(vj_test_suite_run(suite.get()));
    REQUIRE_MESSAGE((static_cast<bool>(results)), "Results should not be nullptr");

    vj::TestResultsView const view(results.get());
    vj::TestStatsView const stats = view.stats();
    REQUIRE_MESSAGE((view.count() == 2), "Should have 2 tests");
    REQUIRE_MESSAGE((stats.total() == 2), "Should report 2 tests");
    REQUIRE_MESSAGE((stats.passed() == 2), "All should pass");
    REQUIRE_MESSAGE((stats.failed() == 0), "None should fail");
    REQUIRE_MESSAGE((view.all_passed()), "All passed should be true");
    
}

TEST_CASE("run failing tests") {
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    vj_test_suite_add(suite, "fail", sample_failing_test);
    
    VjTestResults* results = vj_test_suite_run(suite);
    REQUIRE_MESSAGE((results != nullptr), "Results should not be nullptr");

    VjTestStats const stats = vj_test_results_stats(results);
    REQUIRE_MESSAGE((stats.total == 1), "Should have 1 test");
    REQUIRE_MESSAGE((stats.passed == 0), "None should pass");
    REQUIRE_MESSAGE((stats.failed == 1), "1 should fail");
    REQUIRE_MESSAGE((!vj_test_results_all_passed(results)), "All passed should be false");
    
    vj_test_results_free(results);
    vj_test_suite_free(suite);
}

TEST_CASE("run skipped tests") {
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    vj_test_suite_add(suite, "skip", sample_skipping_test);
    
    VjTestResults* results = vj_test_suite_run(suite);
    REQUIRE_MESSAGE((results != nullptr), "Results should not be nullptr");

    VjTestStats const stats = vj_test_results_stats(results);
    REQUIRE_MESSAGE((stats.total == 1), "Should have 1 test");
    REQUIRE_MESSAGE((stats.skipped == 1), "1 should be skipped");
    
    vj_test_results_free(results);
    vj_test_suite_free(suite);
}

TEST_CASE("run mixed tests") {
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    vj_test_suite_add(suite, "pass", sample_passing_test);
    vj_test_suite_add(suite, "fail", sample_failing_test);
    vj_test_suite_add(suite, "skip", sample_skipping_test);
    
    VjTestResults* results = vj_test_suite_run(suite);
    REQUIRE_MESSAGE((results != nullptr), "Results should not be nullptr");

    VjTestStats const stats = vj_test_results_stats(results);
    REQUIRE_MESSAGE((stats.total == 3), "Should have 3 tests");
    REQUIRE_MESSAGE((stats.passed == 1), "1 should pass");
    REQUIRE_MESSAGE((stats.failed == 1), "1 should fail");
    REQUIRE_MESSAGE((stats.skipped == 1), "1 should be skipped");
    
    vj_test_results_free(results);
    vj_test_suite_free(suite);
}

// ============================================================================
// Fixtures Tests
// ============================================================================

TEST_CASE("fixtures before each") {
    setup_counter = 0;
    teardown_counter = 0;
    
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    vj_test_suite_set_before_each(suite, sample_setup);
    vj_test_suite_set_after_each(suite, sample_teardown);
    
    vj_test_suite_add(suite, "test1", sample_passing_test);
    vj_test_suite_add(suite, "test2", sample_passing_test);
    vj_test_suite_add(suite, "test3", sample_passing_test);
    
    VjTestResults* results = vj_test_suite_run(suite);
    
    REQUIRE_MESSAGE((setup_counter == 3), "Setup should be called 3 times");
    REQUIRE_MESSAGE((teardown_counter == 3), "Teardown should be called 3 times");
    
    vj_test_results_free(results);
    vj_test_suite_free(suite);
}

TEST_CASE("fixtures setup teardown") {
    setup_counter = 0;
    teardown_counter = 0;
    
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    vj_test_suite_set_setup(suite, sample_setup);
    vj_test_suite_set_teardown(suite, sample_teardown);
    
    vj_test_suite_add(suite, "test1", sample_passing_test);
    vj_test_suite_add(suite, "test2", sample_passing_test);
    
    VjTestResults* results = vj_test_suite_run(suite);
    
    REQUIRE_MESSAGE((setup_counter == 1), "Suite setup should be called once");
    REQUIRE_MESSAGE((teardown_counter == 1), "Suite teardown should be called once");
    
    vj_test_results_free(results);
    vj_test_suite_free(suite);
}

// ============================================================================
// Results Access Tests
// ============================================================================

TEST_CASE("results access") {
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    vj_test_suite_add(suite, "test1", sample_passing_test);
    vj_test_suite_add(suite, "test2", sample_failing_test);
    
    VjTestResults* results = vj_test_suite_run(suite);
    
    REQUIRE_MESSAGE((vj_test_results_count(results) == 2), "Should have 2 results");
    
    const VjTestCaseInfo* info0 = vj_test_results_get(results, 0);
    REQUIRE_MESSAGE((info0 != nullptr), "First result should exist");
    REQUIRE_MESSAGE((strcmp(info0->name, "test1") == 0), "Name should match");
    REQUIRE_MESSAGE((info0->status == VJ_TEST_PASSED), "Should be passed");
    
    const VjTestCaseInfo* info1 = vj_test_results_get(results, 1);
    REQUIRE_MESSAGE((info1 != nullptr), "Second result should exist");
    REQUIRE_MESSAGE((strcmp(info1->name, "test2") == 0), "Name should match");
    REQUIRE_MESSAGE((info1->status == VJ_TEST_FAILED), "Should be failed");
    REQUIRE_MESSAGE((info1->failure_message != nullptr), "Should have failure message");
    
    const VjTestCaseInfo* invalid = vj_test_results_get(results, 99);
    REQUIRE_MESSAGE((invalid == nullptr), "Invalid index should return nullptr");
    
    vj_test_results_free(results);
    vj_test_suite_free(suite);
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

TEST_CASE("assertion comparisons") {
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    
    vj_test_suite_add(suite, "eq", assertion_eq_pass);
    vj_test_suite_add(suite, "ne", assertion_ne_pass);
    vj_test_suite_add(suite, "lt", assertion_lt_pass);
    vj_test_suite_add(suite, "le", assertion_le_pass);
    vj_test_suite_add(suite, "gt", assertion_gt_pass);
    vj_test_suite_add(suite, "ge", assertion_ge_pass);
    
    VjTestResults* results = vj_test_suite_run(suite);
    
    REQUIRE_MESSAGE((vj_test_results_all_passed(results)), "All comparisons should pass");
    
    vj_test_results_free(results);
    vj_test_suite_free(suite);
}

static void assertion_null_pass(VjTestContext* ctx) {
    VJ_ASSERT_NULL(ctx, nullptr);
}

static void assertion_not_null_pass(VjTestContext* ctx) {
    int x = 5;
    VJ_ASSERT_NOT_NULL(ctx, &x);
}

TEST_CASE("assertion null") {
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    
    vj_test_suite_add(suite, "null", assertion_null_pass);
    vj_test_suite_add(suite, "not_null", assertion_not_null_pass);
    
    VjTestResults* results = vj_test_suite_run(suite);
    
    REQUIRE_MESSAGE((vj_test_results_all_passed(results)), "Null assertions should pass");
    
    vj_test_results_free(results);
    vj_test_suite_free(suite);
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

TEST_CASE("assertion strings") {
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    
    vj_test_suite_add(suite, "str_eq", assertion_str_eq_pass);
    vj_test_suite_add(suite, "str_ne", assertion_str_ne_pass);
    vj_test_suite_add(suite, "str_contains", assertion_str_contains_pass);
    vj_test_suite_add(suite, "str_starts", assertion_str_starts_pass);
    vj_test_suite_add(suite, "str_ends", assertion_str_ends_pass);
    
    VjTestResults* results = vj_test_suite_run(suite);
    
    REQUIRE_MESSAGE((vj_test_results_all_passed(results)), "String assertions should pass");
    
    vj_test_results_free(results);
    vj_test_suite_free(suite);
}

static void assertion_float_eq_pass(VjTestContext* ctx) {
    VJ_ASSERT_FLOAT_EQ(ctx, 3.14159, 3.14160, 0.001);
}

static void assertion_float_ne_pass(VjTestContext* ctx) {
    VJ_ASSERT_FLOAT_NE(ctx, 3.14, 2.71, 0.01);
}

TEST_CASE("assertion floats") {
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    
    vj_test_suite_add(suite, "float_eq", assertion_float_eq_pass);
    vj_test_suite_add(suite, "float_ne", assertion_float_ne_pass);
    
    VjTestResults* results = vj_test_suite_run(suite);
    
    REQUIRE_MESSAGE((vj_test_results_all_passed(results)), "Float assertions should pass");
    
    vj_test_results_free(results);
    vj_test_suite_free(suite);
}

static void assertion_mem_eq_pass(VjTestContext* ctx) {
    uint8_t a[] = {1, 2, 3, 4, 5};
    uint8_t b[] = {1, 2, 3, 4, 5};
    VJ_ASSERT_MEM_EQ(ctx, a, b, 5);
}

TEST_CASE("assertion memory") {
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    
    vj_test_suite_add(suite, "mem_eq", assertion_mem_eq_pass);
    
    VjTestResults* results = vj_test_suite_run(suite);
    
    REQUIRE_MESSAGE((vj_test_results_all_passed(results)), "Memory assertions should pass");
    
    vj_test_results_free(results);
    vj_test_suite_free(suite);
}

// ============================================================================
// Mock Tests
// ============================================================================

TEST_CASE("mock create") {
    VjMock* mock = vj_mock_create("test_mock");
    REQUIRE_MESSAGE((mock != nullptr), "Mock should be created");
    
    vj_mock_free(mock);
}

TEST_CASE("mock expect") {
    VjMock* mock = vj_mock_create("test_mock");
    
    VjMockCall* call = vj_mock_expect(mock, "my_function");
    REQUIRE_MESSAGE((call != nullptr), "Mock call should be created");
    
    vj_mock_with_int(call, 0, 42);
    vj_mock_returns_int(call, 100);
    
    vj_mock_free(mock);
}

TEST_CASE("mock reset") {
    VjMock* mock = vj_mock_create("test_mock");
    
    vj_mock_expect(mock, "my_function");
    vj_mock_reset(mock);
    
    vj_mock_free(mock);
}

// ============================================================================
// Config Tests
// ============================================================================

TEST_CASE("config default") {
    VjTestConfig const config = vj_test_config_default();

    REQUIRE_MESSAGE((config.verbose == false), "Default verbose should be false");
    REQUIRE_MESSAGE((config.fail_fast == false), "Default fail_fast should be false");
    REQUIRE_MESSAGE((config.shuffle == false), "Default shuffle should be false");
    REQUIRE_MESSAGE((config.parallel == false), "Default parallel should be false");
    
}

TEST_CASE("run with config") {
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    vj_test_suite_add(suite, "test1", sample_passing_test);
    
    VjTestConfig config = vj_test_config_default();
    config.verbose = true;
    
    VjTestResults* results = vj_test_suite_run_with_config(suite, &config);
    REQUIRE_MESSAGE((results != nullptr), "Results should not be nullptr");
    REQUIRE_MESSAGE((vj_test_results_all_passed(results)), "Test should pass");
    
    vj_test_results_free(results);
    vj_test_suite_free(suite);
}

// ============================================================================
// Filter Tests
// ============================================================================

TEST_CASE("filter exact") {
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    vj_test_suite_add(suite, "test_one", sample_passing_test);
    vj_test_suite_add(suite, "test_two", sample_passing_test);
    vj_test_suite_add(suite, "test_three", sample_passing_test);
    
    VjTestResults* results = vj_test_suite_run_filtered(suite, "test_one");
    
    REQUIRE_MESSAGE((vj_test_results_count(results) == 1), "Should match 1 test");
    
    vj_test_results_free(results);
    vj_test_suite_free(suite);
}

TEST_CASE("filter wildcard") {
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    vj_test_suite_add(suite, "test_one", sample_passing_test);
    vj_test_suite_add(suite, "test_two", sample_passing_test);
    vj_test_suite_add(suite, "other", sample_passing_test);
    
    VjTestResults* results = vj_test_suite_run_filtered(suite, "test_*");
    
    REQUIRE_MESSAGE((vj_test_results_count(results) == 2), "Should match 2 tests");
    
    vj_test_results_free(results);
    vj_test_suite_free(suite);
}

// ============================================================================
// Export Tests
// ============================================================================

TEST_CASE("export json") {
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    vj_test_suite_add(suite, "pass", sample_passing_test);
    vj_test_suite_add(suite, "fail", sample_failing_test);
    
    VjTestResults* results = vj_test_suite_run(suite);

    bool const ok = vj_test_results_export_json(results, "/tmp/test_results.json");
    REQUIRE_MESSAGE((ok), "Export should succeed");
    
    // Verify file exists
    FILE* f = fopen("/tmp/test_results.json", "r");
    REQUIRE_MESSAGE((f != nullptr), "Output file should exist");
    fclose(f);
    
    vj_test_results_free(results);
    vj_test_suite_free(suite);
}

TEST_CASE("export junit") {
    VjTestSuite* suite = vj_test_suite_create("TestSuite");
    vj_test_suite_add(suite, "pass", sample_passing_test);
    vj_test_suite_add(suite, "fail", sample_failing_test);
    
    VjTestResults* results = vj_test_suite_run(suite);

    bool const ok = vj_test_results_export_junit(results, "/tmp/test_results.xml");
    REQUIRE_MESSAGE((ok), "Export should succeed");
    
    // Verify file exists
    FILE* f = fopen("/tmp/test_results.xml", "r");
    REQUIRE_MESSAGE((f != nullptr), "Output file should exist");
    fclose(f);
    
    vj_test_results_free(results);
    vj_test_suite_free(suite);
}

// ============================================================================
// Null Safety Tests
// ============================================================================

TEST_CASE("null safety") {
    // These should not crash
    vj_test_suite_free(nullptr);
    vj_test_suite_add(nullptr, "test", sample_passing_test);
    vj_test_suite_set_setup(nullptr, sample_setup);
    
    REQUIRE_MESSAGE((vj_test_suite_count(nullptr) == 0), "nullptr suite count should be 0");
    REQUIRE_MESSAGE((vj_test_suite_run(nullptr) == nullptr), "nullptr suite run should return nullptr");
    
    vj_test_results_free(nullptr);
    REQUIRE_MESSAGE((!vj_test_results_all_passed(nullptr)), "nullptr results should return false");
    
    vj_mock_free(nullptr);
    REQUIRE_MESSAGE((vj_mock_expect(nullptr, "func") == nullptr), "nullptr mock expect should return nullptr");
    
}


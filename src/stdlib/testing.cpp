/**
 * @file testing.cpp
 * @brief VJ Testing Framework Implementation
 */

#include "../utils/vj_alloc.hpp"
#include "vj/testing.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstdint>

#include <cstring>
#include <cstdio>
#include <cstdarg>
#include <cmath>
#include <ctime>
#include <time.h>

#include "vj/testing_impl.hpp"

#define vj_test_suite_create vj_test_suite_create_impl
#define vj_test_suite_free vj_test_suite_free_impl
#define vj_test_suite_set_description vj_test_suite_set_description_impl
#define vj_test_suite_add vj_test_suite_add_impl
#define vj_test_suite_add_with_desc vj_test_suite_add_with_desc_impl
#define vj_test_suite_add_parametric vj_test_suite_add_parametric_impl
#define vj_test_suite_set_setup vj_test_suite_set_setup_impl
#define vj_test_suite_set_teardown vj_test_suite_set_teardown_impl
#define vj_test_suite_set_before_each vj_test_suite_set_before_each_impl
#define vj_test_suite_set_after_each vj_test_suite_set_after_each_impl
#define vj_test_suite_add_child vj_test_suite_add_child_impl
#define vj_test_suite_count vj_test_suite_count_impl
#define vj_test_ctx_get_data vj_test_ctx_get_data_impl
#define vj_test_ctx_set_data vj_test_ctx_set_data_impl
#define vj_test_ctx_get_param vj_test_ctx_get_param_impl
#define vj_test_ctx_get_name vj_test_ctx_get_name_impl
#define vj_test_skip vj_test_skip_impl
#define vj_test_fail vj_test_fail_impl
#define vj_test_log vj_test_log_impl
#define vj_test_assert_impl vj_test_assert_core_impl
#define vj_test_assert_msg_impl vj_test_assert_msg_core_impl
#define vj_test_assert_eq_impl vj_test_assert_eq_core_impl
#define vj_test_assert_ne_impl vj_test_assert_ne_core_impl
#define vj_test_assert_lt_impl vj_test_assert_lt_core_impl
#define vj_test_assert_le_impl vj_test_assert_le_core_impl
#define vj_test_assert_gt_impl vj_test_assert_gt_core_impl
#define vj_test_assert_ge_impl vj_test_assert_ge_core_impl
#define vj_test_assert_null_impl vj_test_assert_null_core_impl
#define vj_test_assert_not_null_impl vj_test_assert_not_null_core_impl
#define vj_test_assert_str_eq_impl vj_test_assert_str_eq_core_impl
#define vj_test_assert_str_ne_impl vj_test_assert_str_ne_core_impl
#define vj_test_assert_str_contains_impl vj_test_assert_str_contains_core_impl
#define vj_test_assert_str_starts_impl vj_test_assert_str_starts_core_impl
#define vj_test_assert_str_ends_impl vj_test_assert_str_ends_core_impl
#define vj_test_assert_mem_eq_impl vj_test_assert_mem_eq_core_impl
#define vj_test_assert_float_eq_impl vj_test_assert_float_eq_core_impl
#define vj_test_assert_float_ne_impl vj_test_assert_float_ne_core_impl
#define vj_test_suite_run vj_test_suite_run_impl
#define vj_test_suite_run_filtered vj_test_suite_run_filtered_impl
#define vj_test_suite_run_parallel vj_test_suite_run_parallel_impl
#define vj_test_config_default vj_test_config_default_impl
#define vj_test_suite_run_with_config vj_test_suite_run_with_config_impl
#define vj_test_results_stats vj_test_results_stats_impl
#define vj_test_results_count vj_test_results_count_impl
#define vj_test_results_get vj_test_results_get_impl
#define vj_test_results_all_passed vj_test_results_all_passed_impl
#define vj_test_results_print vj_test_results_print_impl
#define vj_test_results_export_junit vj_test_results_export_junit_impl
#define vj_test_results_export_json vj_test_results_export_json_impl
#define vj_test_results_free vj_test_results_free_impl
#define vj_mock_create vj_mock_create_impl
#define vj_mock_free vj_mock_free_impl
#define vj_mock_expect vj_mock_expect_impl
#define vj_mock_with_int vj_mock_with_int_impl
#define vj_mock_with_string vj_mock_with_string_impl
#define vj_mock_with_ptr vj_mock_with_ptr_impl
#define vj_mock_with_any vj_mock_with_any_impl
#define vj_mock_returns_int vj_mock_returns_int_impl
#define vj_mock_returns_ptr vj_mock_returns_ptr_impl
#define vj_mock_times vj_mock_times_impl
#define vj_mock_any_times vj_mock_any_times_impl
#define vj_mock_call vj_mock_call_impl
#define vj_mock_verify vj_mock_verify_impl
#define vj_mock_reset vj_mock_reset_impl
#define vj_benchmark_run vj_benchmark_run_impl
#define vj_benchmark_print vj_benchmark_print_impl


// ============================================================================
// Internal Structures
// ============================================================================

struct VjTestCase {
    char* name;
    char* description;
    VjTestFunc* func;
    VjTestParamFunc* param_func;
    VjTestStatus status;
    double duration_ms;
    char* failure_file;
    int failure_line;
    char* failure_message;
    int assertion_count;
    int assertion_passed;
};

struct VjTestSuite {
    char* name;
    char* description;
    VjTestCase** tests;
    int test_count;
    int test_capacity;
    VjTestSuite** children;
    int child_count;
    int child_capacity;
    VjTestFixtureFunc* setup;
    VjTestFixtureFunc* teardown;
    VjTestFixtureFunc* before_each;
    VjTestFixtureFunc* after_each;
};

struct VjTestContext {
    VjTestCase* current_test;
    void* user_data;
    void* param_data;
    bool test_failed;
    bool test_skipped;
    char* skip_reason;
    char** log_messages;
    int log_count;
    int log_capacity;
};

struct VjTestResults {
    VjTestCaseInfo* tests;
    int count;
    int capacity;
    VjTestStats stats;
};

// Mock structures
#define VJ_MOCK_MAX_ARGS 8

enum class VjMockArgType : uint8_t {
    VJ_MOCK_ARG_ANY,
    VJ_MOCK_ARG_INT,
    VJ_MOCK_ARG_STRING,
    VJ_MOCK_ARG_PTR
};

using enum VjMockArgType;

struct VjMockArg {
    VjMockArgType type;
    int64_t int_val = 0;
    const char* str_val = nullptr;
    const void* ptr_val = nullptr;
};

struct VjMockCall {
    char* func_name;
    VjMockArg args[VJ_MOCK_MAX_ARGS];
    int arg_count;
    int64_t return_int;
    void* return_ptr;
    bool has_return;
    int expected_times;
    int actual_times;
    bool any_times;
};

struct VjMock {
    char* name;
    VjMockCall** expectations;
    int expectation_count;
    int expectation_capacity;
};

namespace vj::testing {

// ============================================================================
// Helper Functions
// ============================================================================

static double get_time_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts); // NOLINT(misc-include-cleaner): POSIX monotonic clock API.
    return (static_cast<double>(ts.tv_sec) * 1000.0) +
           (static_cast<double>(ts.tv_nsec) / 1000000.0);
}

static char* strdup_safe(const char* str) {
    return str ? vj_heap_strdup(str) : nullptr;
}

static bool pattern_match(const char* pattern, const char* str) {
    if (!pattern || !str) return false;
    
    while (*pattern && *str) {
        if (*pattern == '*') {
            pattern++;
            if (!*pattern) return true;
            while (*str) {
                if (pattern_match(pattern, str)) return true;
                str++;
            }
            return false;
        }
        if (*pattern != *str) return false;
        pattern++;
        str++;
    }
    
    while (*pattern == '*') pattern++;
    return *pattern == '\0' && *str == '\0';
}

// ============================================================================
// Test Suite Implementation
// ============================================================================

VjTestSuite* vj_test_suite_create(const char* name) {
    VjTestSuite* suite = static_cast<VjTestSuite*>(vj_heap_calloc(1, sizeof(VjTestSuite)));
    if (!suite) return nullptr;
    
    suite->name = strdup_safe(name);
    suite->test_capacity = 16;
    suite->tests = static_cast<decltype(suite->tests)>(vj_heap_calloc(suite->test_capacity, sizeof(VjTestCase*)));
    suite->child_capacity = 4;
    suite->children = static_cast<decltype(suite->children)>(vj_heap_calloc(suite->child_capacity, sizeof(VjTestSuite*)));
    
    return suite;
}

void vj_test_suite_free(VjTestSuite* suite) {
    if (!suite) return;
    
    for (int i = 0; i < suite->test_count; i++) {
        VjTestCase* tc = suite->tests[i];
        if (tc) {
            vj_heap_free(tc->name);
            vj_heap_free(tc->description);
            vj_heap_free(tc->failure_file);
            vj_heap_free(tc->failure_message);
            vj_heap_free(tc);
        }
    }
    vj_heap_free(suite->tests);
    
    for (int i = 0; i < suite->child_count; i++) {
        vj_test_suite_free(suite->children[i]);
    }
    vj_heap_free(suite->children);
    
    vj_heap_free(suite->name);
    vj_heap_free(suite->description);
    vj_heap_free(suite);
}

void vj_test_suite_set_description(VjTestSuite* suite, const char* description) {
    if (!suite) return;
    vj_heap_free(suite->description);
    suite->description = strdup_safe(description);
}

static VjTestCase* test_case_create(const char* name, VjTestFunc* func) {
    VjTestCase* tc = static_cast<VjTestCase*>(vj_heap_calloc(1, sizeof(VjTestCase)));
    if (!tc) return nullptr;
    tc->name = strdup_safe(name);
    tc->func = func;
    tc->status = VJ_TEST_PENDING;
    return tc;
}

void vj_test_suite_add(VjTestSuite* suite, const char* name, VjTestFunc* func) {
    if (!suite || !func) return;
    
    if (suite->test_count >= suite->test_capacity) {
        suite->test_capacity *= 2;
        suite->tests = static_cast<decltype(suite->tests)>(vj_heap_realloc(suite->tests, 
                               suite->test_capacity * sizeof(VjTestCase*)));
    }
    
    suite->tests[suite->test_count++] = test_case_create(name, func);
}

void vj_test_suite_add_with_desc(VjTestSuite* suite, const char* name,
                                  const char* description, VjTestFunc* func) {
    vj_test_suite_add(suite, name, func);
    if (suite->test_count > 0) {
        VjTestCase* tc = suite->tests[suite->test_count - 1];
        tc->description = strdup_safe(description);
    }
}

void vj_test_suite_add_parametric(VjTestSuite* suite, const char* name,
                                   VjTestFunc* func, VjTestParamFunc* param_func) {
    vj_test_suite_add(suite, name, func);
    if (suite->test_count > 0) {
        suite->tests[suite->test_count - 1]->param_func = param_func;
    }
}

void vj_test_suite_set_setup(VjTestSuite* suite, VjTestFixtureFunc* setup) {
    if (suite) suite->setup = setup;
}

void vj_test_suite_set_teardown(VjTestSuite* suite, VjTestFixtureFunc* teardown) {
    if (suite) suite->teardown = teardown;
}

void vj_test_suite_set_before_each(VjTestSuite* suite, VjTestFixtureFunc* before_each) {
    if (suite) suite->before_each = before_each;
}

void vj_test_suite_set_after_each(VjTestSuite* suite, VjTestFixtureFunc* after_each) {
    if (suite) suite->after_each = after_each;
}

void vj_test_suite_add_child(VjTestSuite* parent, VjTestSuite* child) {
    if (!parent || !child) return;
    
    if (parent->child_count >= parent->child_capacity) {
        parent->child_capacity *= 2;
        parent->children = static_cast<decltype(parent->children)>(vj_heap_realloc(parent->children,
                                   parent->child_capacity * sizeof(VjTestSuite*)));
    }
    
    parent->children[parent->child_count++] = child;
}

int vj_test_suite_count(VjTestSuite* suite) {
    if (!suite) return 0;
    int count = suite->test_count;
    for (int i = 0; i < suite->child_count; i++) {
        count += vj_test_suite_count(suite->children[i]);
    }
    return count;
}

// ============================================================================
// Test Context Implementation
// ============================================================================

static VjTestContext* context_create(void) {
    VjTestContext* ctx = static_cast<VjTestContext*>(vj_heap_calloc(1, sizeof(VjTestContext)));
    if (!ctx) return nullptr;
    ctx->log_capacity = 16;
    ctx->log_messages = static_cast<decltype(ctx->log_messages)>(vj_heap_calloc(ctx->log_capacity, sizeof(char*)));
    return ctx;
}

static void context_free(VjTestContext* ctx) {
    if (!ctx) return;
    for (int i = 0; i < ctx->log_count; i++) {
        vj_heap_free(ctx->log_messages[i]);
    }
    vj_heap_free(ctx->log_messages);
    vj_heap_free(ctx->skip_reason);
    vj_heap_free(ctx);
}

static void context_reset(VjTestContext* ctx) {
    if (!ctx) return;
    ctx->test_failed = false;
    ctx->test_skipped = false;
    vj_heap_free(ctx->skip_reason);
    ctx->skip_reason = nullptr;
    for (int i = 0; i < ctx->log_count; i++) {
        vj_heap_free(ctx->log_messages[i]);
    }
    ctx->log_count = 0;
    ctx->param_data = nullptr;
}

void* vj_test_ctx_get_data(VjTestContext* ctx) {
    return ctx ? ctx->user_data : nullptr;
}

void vj_test_ctx_set_data(VjTestContext* ctx, void* data) {
    if (ctx) ctx->user_data = data;
}

void* vj_test_ctx_get_param(VjTestContext* ctx) {
    return ctx ? ctx->param_data : nullptr;
}

const char* vj_test_ctx_get_name(VjTestContext* ctx) {
    return (ctx && ctx->current_test) ? ctx->current_test->name : nullptr;
}

void vj_test_skip(VjTestContext* ctx, const char* reason) {
    if (!ctx) return;
    ctx->test_skipped = true;
    ctx->skip_reason = strdup_safe(reason);
}

void vj_test_fail(VjTestContext* ctx, const char* message) {
    if (!ctx) return;
    ctx->test_failed = true;
    if (ctx->current_test && !ctx->current_test->failure_message) {
        ctx->current_test->failure_message = strdup_safe(message);
    }
}

void vj_test_log_v_impl(VjTestContext* ctx, const char* format, va_list args) {
    if (!ctx) return;
    
    char buffer[1024];
    vsnprintf(buffer, sizeof(buffer), format, args);
    
    if (ctx->log_count >= ctx->log_capacity) {
        ctx->log_capacity *= 2;
        ctx->log_messages = vj_heap_realloc(ctx->log_messages,
                                            ctx->log_capacity * sizeof(char*));
    }
    
    ctx->log_messages[ctx->log_count++] = vj_heap_strdup(buffer);
}

void vj_test_log_impl(VjTestContext* ctx, const char* format, ...) {
    va_list args;
    va_start(args, format);
    vj_test_log_v_impl(ctx, format, args);
    va_end(args);
}

// ============================================================================
// Assertion Implementation
// ============================================================================

static void record_failure(VjTestContext* ctx, const char* message,
                           const char* file, int line) {
    if (!ctx || !ctx->current_test) return;
    
    ctx->test_failed = true;
    VjTestCase* tc = ctx->current_test;
    
    if (!tc->failure_message) {
        tc->failure_file = strdup_safe(file);
        tc->failure_line = line;
        tc->failure_message = strdup_safe(message);
    }
}

void vj_test_assert_impl(VjTestContext* ctx, bool condition,
                          const char* expr, const char* file, int line) {
    if (!ctx || !ctx->current_test) return;
    ctx->current_test->assertion_count++;
    
    if (condition) {
        ctx->current_test->assertion_passed++;
    } else {
        char msg[256];
        snprintf(msg, sizeof(msg), "Assertion failed: %s", expr);
        record_failure(ctx, msg, file, line);
    }
}

void vj_test_assert_msg_impl(VjTestContext* ctx, bool condition,
                              const char* message, const char* file, int line) {
    if (!ctx || !ctx->current_test) return;
    ctx->current_test->assertion_count++;
    
    if (condition) {
        ctx->current_test->assertion_passed++;
    } else {
        record_failure(ctx, message, file, line);
    }
}

void vj_test_assert_eq_impl(VjTestContext* ctx, int64_t expected, int64_t actual,
                             const char* expected_expr, const char* actual_expr,
                             const char* file, int line) {
    if (!ctx || !ctx->current_test) return;
    ctx->current_test->assertion_count++;
    
    if (expected == actual) {
        ctx->current_test->assertion_passed++;
    } else {
        char msg[256];
        snprintf(msg, sizeof(msg), 
                 "Expected %s (%lld) == %s (%lld)",
                 expected_expr, (long long)expected,
                 actual_expr, (long long)actual);
        record_failure(ctx, msg, file, line);
    }
}

void vj_test_assert_ne_impl(VjTestContext* ctx, int64_t a, int64_t b,
                             const char* a_expr, const char* b_expr,
                             const char* file, int line) {
    if (!ctx || !ctx->current_test) return;
    ctx->current_test->assertion_count++;
    
    if (a != b) {
        ctx->current_test->assertion_passed++;
    } else {
        char msg[256];
        snprintf(msg, sizeof(msg), 
                 "Expected %s (%lld) != %s (%lld)",
                 a_expr, (long long)a, b_expr, (long long)b);
        record_failure(ctx, msg, file, line);
    }
}

void vj_test_assert_lt_impl(VjTestContext* ctx, int64_t a, int64_t b,
                             const char* a_expr, const char* b_expr,
                             const char* file, int line) {
    if (!ctx || !ctx->current_test) return;
    ctx->current_test->assertion_count++;
    
    if (a < b) {
        ctx->current_test->assertion_passed++;
    } else {
        char msg[256];
        snprintf(msg, sizeof(msg), 
                 "Expected %s (%lld) < %s (%lld)",
                 a_expr, (long long)a, b_expr, (long long)b);
        record_failure(ctx, msg, file, line);
    }
}

void vj_test_assert_le_impl(VjTestContext* ctx, int64_t a, int64_t b,
                             const char* a_expr, const char* b_expr,
                             const char* file, int line) {
    if (!ctx || !ctx->current_test) return;
    ctx->current_test->assertion_count++;
    
    if (a <= b) {
        ctx->current_test->assertion_passed++;
    } else {
        char msg[256];
        snprintf(msg, sizeof(msg), 
                 "Expected %s (%lld) <= %s (%lld)",
                 a_expr, (long long)a, b_expr, (long long)b);
        record_failure(ctx, msg, file, line);
    }
}

void vj_test_assert_gt_impl(VjTestContext* ctx, int64_t a, int64_t b,
                             const char* a_expr, const char* b_expr,
                             const char* file, int line) {
    if (!ctx || !ctx->current_test) return;
    ctx->current_test->assertion_count++;
    
    if (a > b) {
        ctx->current_test->assertion_passed++;
    } else {
        char msg[256];
        snprintf(msg, sizeof(msg), 
                 "Expected %s (%lld) > %s (%lld)",
                 a_expr, (long long)a, b_expr, (long long)b);
        record_failure(ctx, msg, file, line);
    }
}

void vj_test_assert_ge_impl(VjTestContext* ctx, int64_t a, int64_t b,
                             const char* a_expr, const char* b_expr,
                             const char* file, int line) {
    if (!ctx || !ctx->current_test) return;
    ctx->current_test->assertion_count++;
    
    if (a >= b) {
        ctx->current_test->assertion_passed++;
    } else {
        char msg[256];
        snprintf(msg, sizeof(msg), 
                 "Expected %s (%lld) >= %s (%lld)",
                 a_expr, (long long)a, b_expr, (long long)b);
        record_failure(ctx, msg, file, line);
    }
}

void vj_test_assert_null_impl(VjTestContext* ctx, const void* ptr,
                               const char* expr, const char* file, int line) {
    if (!ctx || !ctx->current_test) return;
    ctx->current_test->assertion_count++;
    
    if (ptr == nullptr) {
        ctx->current_test->assertion_passed++;
    } else {
        char msg[256];
        snprintf(msg, sizeof(msg), "Expected %s to be nullptr", expr);
        record_failure(ctx, msg, file, line);
    }
}

void vj_test_assert_not_null_impl(VjTestContext* ctx, const void* ptr,
                                   const char* expr, const char* file, int line) {
    if (!ctx || !ctx->current_test) return;
    ctx->current_test->assertion_count++;
    
    if (ptr != nullptr) {
        ctx->current_test->assertion_passed++;
    } else {
        char msg[256];
        snprintf(msg, sizeof(msg), "Expected %s to be non-nullptr", expr);
        record_failure(ctx, msg, file, line);
    }
}

void vj_test_assert_str_eq_impl(VjTestContext* ctx,
                                 const char* expected, const char* actual,
                                 const char* expected_expr, const char* actual_expr,
                                 const char* file, int line) {
    if (!ctx || !ctx->current_test) return;
    ctx->current_test->assertion_count++;

    bool const equal = (expected == actual) || ((expected != nullptr) && (actual != nullptr) &&
                                                strcmp(expected, actual) == 0);

    if (equal) {
        ctx->current_test->assertion_passed++;
    } else {
        char msg[512];
        snprintf(msg, sizeof(msg), 
                 "Expected string %s (\"%s\") == %s (\"%s\")",
                 expected_expr, expected ? expected : "(null)",
                 actual_expr, actual ? actual : "(null)");
        record_failure(ctx, msg, file, line);
    }
}

void vj_test_assert_str_ne_impl(VjTestContext* ctx,
                                 const char* a, const char* b,
                                 const char* a_expr, const char* b_expr,
                                 const char* file, int line) {
    if (!ctx || !ctx->current_test) return;
    ctx->current_test->assertion_count++;

    bool const equal = (a == b) || ((a != nullptr) && (b != nullptr) && strcmp(a, b) == 0);

    if (!equal) {
        ctx->current_test->assertion_passed++;
    } else {
        char msg[256];
        snprintf(msg, sizeof(msg), 
                 "Expected %s != %s (both are \"%s\")",
                 a_expr, b_expr, a ? a : "(null)");
        record_failure(ctx, msg, file, line);
    }
}

void vj_test_assert_str_contains_impl(VjTestContext* ctx,
                                       const char* haystack, const char* needle,
                                       const char* haystack_expr, const char* needle_expr,
                                       const char* file, int line) {
    if (!ctx || !ctx->current_test) return;
    ctx->current_test->assertion_count++;
    
    if (haystack && needle && strstr(haystack, needle)) {
        ctx->current_test->assertion_passed++;
    } else {
        char msg[256];
        snprintf(msg, sizeof(msg), 
                 "Expected %s to contain %s",
                 haystack_expr, needle_expr);
        record_failure(ctx, msg, file, line);
    }
}

void vj_test_assert_str_starts_impl(VjTestContext* ctx,
                                     const char* str, const char* prefix,
                                     const char* str_expr, const char* prefix_expr,
                                     const char* file, int line) {
    if (!ctx || !ctx->current_test) return;
    ctx->current_test->assertion_count++;
    
    if (str && prefix && strncmp(str, prefix, strlen(prefix)) == 0) {
        ctx->current_test->assertion_passed++;
    } else {
        char msg[256];
        snprintf(msg, sizeof(msg), 
                 "Expected %s to start with %s",
                 str_expr, prefix_expr);
        record_failure(ctx, msg, file, line);
    }
}

void vj_test_assert_str_ends_impl(VjTestContext* ctx,
                                   const char* str, const char* suffix,
                                   const char* str_expr, const char* suffix_expr,
                                   const char* file, int line) {
    if (!ctx || !ctx->current_test) return;
    ctx->current_test->assertion_count++;
    
    if (str && suffix) {
        size_t const str_len = strlen(str);
        size_t const suffix_len = strlen(suffix);
        if (str_len >= suffix_len && 
            strcmp(str + str_len - suffix_len, suffix) == 0) {
            ctx->current_test->assertion_passed++;
            return;
        }
    }
    
    char msg[256];
    snprintf(msg, sizeof(msg), 
             "Expected %s to end with %s",
             str_expr, suffix_expr);
    record_failure(ctx, msg, file, line);
}

void vj_test_assert_mem_eq_impl(VjTestContext* ctx,
                                 const void* expected, const void* actual, size_t size,
                                 const char* expected_expr, const char* actual_expr,
                                 const char* file, int line) {
    if (!ctx || !ctx->current_test) return;
    ctx->current_test->assertion_count++;
    
    if (expected && actual && memcmp(expected, actual, size) == 0) {
        ctx->current_test->assertion_passed++;
    } else {
        char msg[256];
        snprintf(msg, sizeof(msg), 
                 "Memory mismatch between %s and %s (%zu bytes)",
                 expected_expr, actual_expr, size);
        record_failure(ctx, msg, file, line);
    }
}

void vj_test_assert_float_eq_impl(VjTestContext* ctx,
                                   double expected, double actual, double epsilon,
                                   const char* expected_expr, const char* actual_expr,
                                   const char* file, int line) {
    if (!ctx || !ctx->current_test) return;
    ctx->current_test->assertion_count++;
    
    if (fabs(expected - actual) <= epsilon) {
        ctx->current_test->assertion_passed++;
    } else {
        char msg[256];
        snprintf(msg, sizeof(msg), 
                 "Expected %s (%g) ≈ %s (%g) within %g",
                 expected_expr, expected, actual_expr, actual, epsilon);
        record_failure(ctx, msg, file, line);
    }
}

void vj_test_assert_float_ne_impl(VjTestContext* ctx,
                                   double a, double b, double epsilon,
                                   const char* a_expr, const char* b_expr,
                                   const char* file, int line) {
    if (!ctx || !ctx->current_test) return;
    ctx->current_test->assertion_count++;
    
    if (fabs(a - b) > epsilon) {
        ctx->current_test->assertion_passed++;
    } else {
        char msg[256];
        snprintf(msg, sizeof(msg), 
                 "Expected %s (%g) ≉ %s (%g) within %g",
                 a_expr, a, b_expr, b, epsilon);
        record_failure(ctx, msg, file, line);
    }
}

// ============================================================================
// Test Runner Implementation
// ============================================================================

static void run_single_test(VjTestSuite* suite, VjTestCase* tc, 
                            VjTestContext* ctx, VjTestResults* results) {
    context_reset(ctx);
    ctx->current_test = tc;
    tc->status = VJ_TEST_RUNNING;

    double const start = get_time_ms();

    // Run before_each if set
    if (suite->before_each) {
        suite->before_each(ctx);
    }
    
    // Run the test
    if (!ctx->test_skipped) {
        tc->func(ctx);
    }
    
    // Run after_each if set
    if (suite->after_each) {
        suite->after_each(ctx);
    }
    
    tc->duration_ms = get_time_ms() - start;
    
    // Determine status
    if (ctx->test_skipped) {
        tc->status = VJ_TEST_SKIPPED;
    } else if (ctx->test_failed) {
        tc->status = VJ_TEST_FAILED;
    } else {
        tc->status = VJ_TEST_PASSED;
    }
    
    // Record result
    if (results->count >= results->capacity) {
        results->capacity *= 2;
        results->tests = static_cast<decltype(results->tests)>(vj_heap_realloc(results->tests,
                                 results->capacity * sizeof(VjTestCaseInfo)));
    }
    
    VjTestCaseInfo* info = &results->tests[results->count++];
    info->name = tc->name;
    info->description = tc->description;
    info->status = tc->status;
    info->duration_ms = tc->duration_ms;
    info->failure_file = tc->failure_file;
    info->failure_line = tc->failure_line;
    info->failure_message = tc->failure_message ? vj_heap_strdup(tc->failure_message) : nullptr;
    info->assertion_count = tc->assertion_count;
    info->assertion_passed = tc->assertion_passed;
    
    // Update stats
    results->stats.total++;
    results->stats.total_duration_ms += tc->duration_ms;
    
    switch (tc->status) {
        case VJ_TEST_PASSED: results->stats.passed++; break;
        case VJ_TEST_FAILED: results->stats.failed++; break;
        case VJ_TEST_SKIPPED: results->stats.skipped++; break;
        case VJ_TEST_ERROR: results->stats.errors++; break;
        default: break;
    }
}

static void run_suite_tests(VjTestSuite* suite, VjTestContext* ctx,
                            VjTestResults* results, const char* filter) {
    // Run setup
    if (suite->setup) {
        suite->setup(ctx);
    }
    
    // Run tests
    for (int i = 0; i < suite->test_count; i++) {
        VjTestCase* tc = suite->tests[i];
        
        // Apply filter
        if (filter && !pattern_match(filter, tc->name)) {
            continue;
        }
        
        // Handle parametric tests
        if (tc->param_func) {
            int param_idx = 0;
            void* param_data = nullptr;
            while (tc->param_func(param_idx, &param_data)) {
                ctx->param_data = param_data;
                run_single_test(suite, tc, ctx, results);
                param_idx++;
            }
        } else {
            run_single_test(suite, tc, ctx, results);
        }
    }
    
    // Run child suites
    for (int i = 0; i < suite->child_count; i++) {
        run_suite_tests(suite->children[i], ctx, results, filter);
    }
    
    // Run teardown
    if (suite->teardown) {
        suite->teardown(ctx);
    }
}

VjTestResults* vj_test_suite_run(VjTestSuite* suite) {
    return vj_test_suite_run_filtered(suite, nullptr);
}

VjTestResults* vj_test_suite_run_filtered(VjTestSuite* suite, const char* filter) {
    if (!suite) return nullptr;
    
    VjTestResults* results = static_cast<VjTestResults*>(vj_heap_calloc(1, sizeof(VjTestResults)));
    if (!results) return nullptr;
    
    results->capacity = 32;
    results->tests = static_cast<decltype(results->tests)>(vj_heap_calloc(results->capacity, sizeof(VjTestCaseInfo)));
    
    VjTestContext* ctx = context_create();
    if (!ctx) {
        vj_heap_free(results->tests);
        vj_heap_free(results);
        return nullptr;
    }
    
    run_suite_tests(suite, ctx, results, filter);
    
    context_free(ctx);
    return results;
}

VjTestResults* vj_test_suite_run_parallel(VjTestSuite* suite, int num_threads) {
    // For now, run sequentially (parallel implementation requires more infrastructure)
    (void)num_threads;
    return vj_test_suite_run(suite);
}

VjTestConfig vj_test_config_default(void) {
    VjTestConfig config = {};
    config.verbose = false;
    config.fail_fast = false;
    config.shuffle = false;
    config.parallel = false;
    config.num_threads = 0;
    config.timeout_ms = 0;
    config.filter = nullptr;
    config.output_format = "text";
    config.output_file = nullptr;
    config.seed = (uint32_t)time(nullptr);
    return config;
}

VjTestResults* vj_test_suite_run_with_config(VjTestSuite* suite, 
                                              const VjTestConfig* config) {
    if (!config) {
        return vj_test_suite_run(suite);
    }
    
    VjTestResults* results = vj_test_suite_run_filtered(suite, config->filter);
    
    // Export if output file specified
    if (results && config->output_file) {
        if (strcmp(config->output_format, "json") == 0) {
            vj_test_results_export_json(results, config->output_file);
        } else if (strcmp(config->output_format, "junit") == 0) {
            vj_test_results_export_junit(results, config->output_file);
        }
    }
    
    return results;
}

// ============================================================================
// Test Results Implementation
// ============================================================================

VjTestStats vj_test_results_stats(VjTestResults* results) {
    if (!results) {
        VjTestStats empty = {};
        return empty;
    }
    return results->stats;
}

int vj_test_results_count(VjTestResults* results) {
    return results ? results->count : 0;
}

const VjTestCaseInfo* vj_test_results_get(VjTestResults* results, int index) {
    if (!results || index < 0 || index >= results->count) return nullptr;
    return &results->tests[index];
}

bool vj_test_results_all_passed(VjTestResults* results) {
    return (results != nullptr) && results->stats.failed == 0 && results->stats.errors == 0;
}

void vj_test_results_print(VjTestResults* results) {
    if (!results) return;
    
    printf("\n");
    
    for (int i = 0; i < results->count; i++) {
        const VjTestCaseInfo* info = &results->tests[i];
        
        const char* status_str = "?";
        const char* color_start = "";
        const char* color_end = "\033[0m";
        
        switch (info->status) {
            case VJ_TEST_PASSED:
                status_str = "PASS";
                color_start = "\033[32m"; // Green
                break;
            case VJ_TEST_FAILED:
                status_str = "FAIL";
                color_start = "\033[31m"; // Red
                break;
            case VJ_TEST_SKIPPED:
                status_str = "SKIP";
                color_start = "\033[33m"; // Yellow
                break;
            case VJ_TEST_ERROR:
                status_str = "ERROR";
                color_start = "\033[31m"; // Red
                break;
            default:
                break;
        }
        
        printf("  %s%s%s %s (%.2fms)\n", 
               color_start, status_str, color_end,
               info->name, info->duration_ms);
        
        if (info->status == VJ_TEST_FAILED && info->failure_message) {
            printf("    %s%s%s\n", color_start, info->failure_message, color_end);
            if (info->failure_file) {
                printf("    at %s:%d\n", info->failure_file, info->failure_line);
            }
        }
    }
    
    printf("\n");
    printf("Results: %d total, %d passed, %d failed, %d skipped\n",
           results->stats.total,
           results->stats.passed,
           results->stats.failed,
           results->stats.skipped);
    printf("Time: %.2fms\n", results->stats.total_duration_ms);
}

bool vj_test_results_export_junit(VjTestResults* results, const char* filepath) {
    if (!results || !filepath) return false;
    
    FILE* f = fopen(filepath, "w");
    if (!f) return false;
    
    fprintf(f, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n");
    fprintf(f, "<testsuite name=\"VJ Tests\" tests=\"%d\" failures=\"%d\" "
            "errors=\"%d\" skipped=\"%d\" time=\"%.3f\">\n",
            results->stats.total, results->stats.failed,
            results->stats.errors, results->stats.skipped,
            results->stats.total_duration_ms / 1000.0);
    
    for (int i = 0; i < results->count; i++) {
        const VjTestCaseInfo* info = &results->tests[i];
        
        fprintf(f, "  <testcase name=\"%s\" time=\"%.3f\"",
                info->name, info->duration_ms / 1000.0);
        
        if (info->status == VJ_TEST_PASSED) {
            fprintf(f, "/>\n");
        } else {
            fprintf(f, ">\n");
            
            if (info->status == VJ_TEST_FAILED) {
                fprintf(f, "    <failure message=\"%s\"",
                        info->failure_message ? info->failure_message : "");
                if (info->failure_file) {
                    fprintf(f, " type=\"%s:%d\"", 
                            info->failure_file, info->failure_line);
                }
                fprintf(f, "/>\n");
            } else if (info->status == VJ_TEST_SKIPPED) {
                fprintf(f, "    <skipped/>\n");
            } else if (info->status == VJ_TEST_ERROR) {
                fprintf(f, "    <error/>\n");
            }
            
            fprintf(f, "  </testcase>\n");
        }
    }
    
    fprintf(f, "</testsuite>\n");
    fclose(f);
    return true;
}

bool vj_test_results_export_json(VjTestResults* results, const char* filepath) {
    if (!results || !filepath) return false;
    
    FILE* f = fopen(filepath, "w");
    if (!f) return false;
    
    fprintf(f, "{\n");
    fprintf(f, "  \"stats\": {\n");
    fprintf(f, "    \"total\": %d,\n", results->stats.total);
    fprintf(f, "    \"passed\": %d,\n", results->stats.passed);
    fprintf(f, "    \"failed\": %d,\n", results->stats.failed);
    fprintf(f, "    \"skipped\": %d,\n", results->stats.skipped);
    fprintf(f, "    \"duration_ms\": %.2f\n", results->stats.total_duration_ms);
    fprintf(f, "  },\n");
    fprintf(f, "  \"tests\": [\n");
    
    for (int i = 0; i < results->count; i++) {
        const VjTestCaseInfo* info = &results->tests[i];
        
        const char* status = "unknown";
        switch (info->status) {
            case VJ_TEST_PASSED: status = "passed"; break;
            case VJ_TEST_FAILED: status = "failed"; break;
            case VJ_TEST_SKIPPED: status = "skipped"; break;
            case VJ_TEST_ERROR: status = "error"; break;
            default: break;
        }
        
        fprintf(f, "    {\n");
        fprintf(f, "      \"name\": \"%s\",\n", info->name);
        fprintf(f, "      \"status\": \"%s\",\n", status);
        fprintf(f, "      \"duration_ms\": %.2f", info->duration_ms);
        
        if (info->failure_message) {
            fprintf(f, ",\n      \"failure\": \"%s\"", info->failure_message);
        }
        
        fprintf(f, "\n    }%s\n", i < results->count - 1 ? "," : "");
    }
    
    fprintf(f, "  ]\n");
    fprintf(f, "}\n");
    fclose(f);
    return true;
}

void vj_test_results_free(VjTestResults* results) {
    if (!results) return;
    
    for (int i = 0; i < results->count; i++) {
        vj_heap_free(results->tests[i].failure_message);
    }
    vj_heap_free(results->tests);
    vj_heap_free(results);
}

// ============================================================================
// Mock Implementation
// ============================================================================

VjMock* vj_mock_create(const char* name) {
    VjMock* mock = static_cast<VjMock*>(vj_heap_calloc(1, sizeof(VjMock)));
    if (!mock) return nullptr;
    
    mock->name = strdup_safe(name);
    mock->expectation_capacity = 8;
    mock->expectations = static_cast<decltype(mock->expectations)>(vj_heap_calloc(mock->expectation_capacity, sizeof(VjMockCall*)));
    
    return mock;
}

void vj_mock_free(VjMock* mock) {
    if (!mock) return;
    
    for (int i = 0; i < mock->expectation_count; i++) {
        VjMockCall* call = mock->expectations[i];
        if (call) {
            vj_heap_free(call->func_name);
            vj_heap_free(call);
        }
    }
    vj_heap_free(mock->expectations);
    vj_heap_free(mock->name);
    vj_heap_free(mock);
}

VjMockCall* vj_mock_expect(VjMock* mock, const char* func_name) {
    if (!mock || !func_name) return nullptr;
    
    if (mock->expectation_count >= mock->expectation_capacity) {
        mock->expectation_capacity *= 2;
        mock->expectations = static_cast<decltype(mock->expectations)>(vj_heap_realloc(mock->expectations,
                                     mock->expectation_capacity * sizeof(VjMockCall*)));
    }
    
    VjMockCall* call = static_cast<VjMockCall*>(vj_heap_calloc(1, sizeof(VjMockCall)));
    call->func_name = vj_heap_strdup(func_name);
    call->expected_times = 1;
    
    mock->expectations[mock->expectation_count++] = call;
    return call;
}

VjMockCall* vj_mock_with_int(VjMockCall* call, int index, int64_t value) {
    if (!call || index < 0 || index >= VJ_MOCK_MAX_ARGS) return call;
    call->args[index].type = VJ_MOCK_ARG_INT;
    call->args[index].int_val = value;
    if (index >= call->arg_count) call->arg_count = index + 1;
    return call;
}

VjMockCall* vj_mock_with_string(VjMockCall* call, int index, const char* value) {
    if (!call || index < 0 || index >= VJ_MOCK_MAX_ARGS) return call;
    call->args[index].type = VJ_MOCK_ARG_STRING;
    call->args[index].str_val = value;
    if (index >= call->arg_count) call->arg_count = index + 1;
    return call;
}

VjMockCall* vj_mock_with_ptr(VjMockCall* call, int index, const void* value) {
    if (!call || index < 0 || index >= VJ_MOCK_MAX_ARGS) return call;
    call->args[index].type = VJ_MOCK_ARG_PTR;
    call->args[index].ptr_val = value;
    if (index >= call->arg_count) call->arg_count = index + 1;
    return call;
}

VjMockCall* vj_mock_with_any(VjMockCall* call, int index) {
    if (!call || index < 0 || index >= VJ_MOCK_MAX_ARGS) return call;
    call->args[index].type = VJ_MOCK_ARG_ANY;
    if (index >= call->arg_count) call->arg_count = index + 1;
    return call;
}

VjMockCall* vj_mock_returns_int(VjMockCall* call, int64_t value) {
    if (!call) return nullptr;
    call->return_int = value;
    call->has_return = true;
    return call;
}

VjMockCall* vj_mock_returns_ptr(VjMockCall* call, void* value) {
    if (!call) return nullptr;
    call->return_ptr = value;
    call->has_return = true;
    return call;
}

VjMockCall* vj_mock_times(VjMockCall* call, int count) {
    if (!call) return nullptr;
    call->expected_times = count;
    return call;
}

VjMockCall* vj_mock_any_times(VjMockCall* call) {
    if (!call) return nullptr;
    call->any_times = true;
    return call;
}

void* vj_mock_call(VjMock* mock, const char* func_name,
                   const void** args, int arg_count) {
    if (!mock || !func_name) return nullptr;
    
    // Find matching expectation
    for (int i = 0; i < mock->expectation_count; i++) {
        VjMockCall* exp = mock->expectations[i];
        if (strcmp(exp->func_name, func_name) != 0) continue;
        
        // Check arguments
        bool match = true;
        for (int j = 0; j < exp->arg_count && j < arg_count && match; j++) {
            if (exp->args[j].type == VJ_MOCK_ARG_ANY) continue;
            // Simple pointer comparison for now
            if (exp->args[j].ptr_val != args[j]) match = false;
        }
        
        if (match) {
            exp->actual_times++;
            return exp->return_ptr;
        }
    }
    
    return nullptr;
}

bool vj_mock_verify(VjMock* mock, VjTestContext* ctx) {
    if (!mock) return true;
    
    bool all_met = true;
    
    for (int i = 0; i < mock->expectation_count; i++) {
        VjMockCall const* exp = mock->expectations[i];

        if (exp->any_times) continue;
        
        if (exp->actual_times != exp->expected_times) {
            all_met = false;
            if (ctx) {
                char msg[256];
                snprintf(msg, sizeof(msg),
                         "Mock '%s': expected %s to be called %d times, "
                         "but was called %d times",
                         mock->name, exp->func_name,
                         exp->expected_times, exp->actual_times);
                vj_test_fail(ctx, msg);
            }
        }
    }
    
    return all_met;
}

void vj_mock_reset(VjMock* mock) {
    if (!mock) return;
    
    for (int i = 0; i < mock->expectation_count; i++) {
        mock->expectations[i]->actual_times = 0;
    }
}

// ============================================================================
// Benchmark Implementation
// ============================================================================

VjBenchmarkResult vj_benchmark_run(const char* name, VjTestFunc* func,
                                    VjTestContext* ctx, int iterations) {
    VjBenchmarkResult result = {};
    result.name = name;
    
    // Auto-calibrate iterations if not specified
    if (iterations <= 0) {
        iterations = 1000;
        
        // Quick test run
        double const start = get_time_ms();
        for (int i = 0; i < 10; i++) {
            func(ctx);
        }
        double const elapsed = get_time_ms() - start;

        // Target ~1 second of benchmarking
        if (elapsed > 0) {
            iterations = (int)(10000.0 / elapsed);
            iterations = std::max(iterations, 10);
            iterations = std::min(iterations, 1000000);
        }
    }
    
    result.iterations = iterations;
    
    // Collect samples
    double* times = static_cast<double*>(vj_heap_alloc(iterations * sizeof(double)));
    double total = 0;
    result.min_time_ns = 1e18;
    result.max_time_ns = 0;
    
    for (int i = 0; i < iterations; i++) {
        double const start = get_time_ms();
        func(ctx);
        double const elapsed = (get_time_ms() - start) * 1000000.0;  // Convert to ns

        times[i] = elapsed;
        total += elapsed;

        result.min_time_ns = std::min(elapsed, result.min_time_ns);
        result.max_time_ns = std::max(elapsed, result.max_time_ns);
    }
    
    result.total_time_ms = total / 1000000.0;
    result.mean_time_ns = total / iterations;
    result.ops_per_sec = 1000000000.0 / result.mean_time_ns;
    
    // Calculate standard deviation
    double sum_sq = 0;
    for (int i = 0; i < iterations; i++) {
        double const diff = times[i] - result.mean_time_ns;
        sum_sq += diff * diff;
    }
    result.std_dev_ns = sqrt(sum_sq / iterations);
    
    vj_heap_free(times);
    return result;
}

void vj_benchmark_print(const VjBenchmarkResult* result) {
    if (!result) return;
    
    printf("Benchmark: %s\n", result->name);
    printf("  Iterations: %d\n", result->iterations);
    printf("  Mean:      %.2f ns/op\n", result->mean_time_ns);
    printf("  Min:       %.2f ns\n", result->min_time_ns);
    printf("  Max:       %.2f ns\n", result->max_time_ns);
    printf("  Std Dev:   %.2f ns\n", result->std_dev_ns);
    printf("  Ops/sec:   %.0f\n", result->ops_per_sec);
}

} // namespace vj::testing

#undef vj_test_suite_create
#undef vj_test_suite_free
#undef vj_test_suite_set_description
#undef vj_test_suite_add
#undef vj_test_suite_add_with_desc
#undef vj_test_suite_add_parametric
#undef vj_test_suite_set_setup
#undef vj_test_suite_set_teardown
#undef vj_test_suite_set_before_each
#undef vj_test_suite_set_after_each
#undef vj_test_suite_add_child
#undef vj_test_suite_count
#undef vj_test_ctx_get_data
#undef vj_test_ctx_set_data
#undef vj_test_ctx_get_param
#undef vj_test_ctx_get_name
#undef vj_test_skip
#undef vj_test_fail
#undef vj_test_log
#undef vj_test_assert_impl
#undef vj_test_assert_msg_impl
#undef vj_test_assert_eq_impl
#undef vj_test_assert_ne_impl
#undef vj_test_assert_lt_impl
#undef vj_test_assert_le_impl
#undef vj_test_assert_gt_impl
#undef vj_test_assert_ge_impl
#undef vj_test_assert_null_impl
#undef vj_test_assert_not_null_impl
#undef vj_test_assert_str_eq_impl
#undef vj_test_assert_str_ne_impl
#undef vj_test_assert_str_contains_impl
#undef vj_test_assert_str_starts_impl
#undef vj_test_assert_str_ends_impl
#undef vj_test_assert_mem_eq_impl
#undef vj_test_assert_float_eq_impl
#undef vj_test_assert_float_ne_impl
#undef vj_test_suite_run
#undef vj_test_suite_run_filtered
#undef vj_test_suite_run_parallel
#undef vj_test_config_default
#undef vj_test_suite_run_with_config
#undef vj_test_results_stats
#undef vj_test_results_count
#undef vj_test_results_get
#undef vj_test_results_all_passed
#undef vj_test_results_print
#undef vj_test_results_export_junit
#undef vj_test_results_export_json
#undef vj_test_results_free
#undef vj_mock_create
#undef vj_mock_free
#undef vj_mock_expect
#undef vj_mock_with_int
#undef vj_mock_with_string
#undef vj_mock_with_ptr
#undef vj_mock_with_any
#undef vj_mock_returns_int
#undef vj_mock_returns_ptr
#undef vj_mock_times
#undef vj_mock_any_times
#undef vj_mock_call
#undef vj_mock_verify
#undef vj_mock_reset
#undef vj_benchmark_run
#undef vj_benchmark_print

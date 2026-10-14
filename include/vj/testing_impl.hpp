#pragma once

#include "vj/testing.hpp"

#include <cstdarg>

namespace vj::testing {

VjTestSuite* vj_test_suite_create_impl(const char* name);
void vj_test_suite_free_impl(VjTestSuite* suite);
void vj_test_suite_set_description_impl(VjTestSuite* suite, const char* description);
void vj_test_suite_add_impl(VjTestSuite* suite, const char* name, VjTestFunc func);
void vj_test_suite_add_with_desc_impl(VjTestSuite* suite, const char* name,
                                      const char* description, VjTestFunc func);
void vj_test_suite_add_parametric_impl(VjTestSuite* suite, const char* name,
                                       VjTestFunc func, VjTestParamFunc param_func);
void vj_test_suite_set_setup_impl(VjTestSuite* suite, VjTestFixtureFunc setup);
void vj_test_suite_set_teardown_impl(VjTestSuite* suite, VjTestFixtureFunc teardown);
void vj_test_suite_set_before_each_impl(VjTestSuite* suite, VjTestFixtureFunc before_each);
void vj_test_suite_set_after_each_impl(VjTestSuite* suite, VjTestFixtureFunc after_each);
void vj_test_suite_add_child_impl(VjTestSuite* parent, VjTestSuite* child);
int vj_test_suite_count_impl(VjTestSuite* suite);

void* vj_test_ctx_get_data_impl(VjTestContext* ctx);
void vj_test_ctx_set_data_impl(VjTestContext* ctx, void* data);
void* vj_test_ctx_get_param_impl(VjTestContext* ctx);
const char* vj_test_ctx_get_name_impl(VjTestContext* ctx);
void vj_test_skip_impl(VjTestContext* ctx, const char* reason);
void vj_test_fail_impl(VjTestContext* ctx, const char* message);
void vj_test_log_v_impl(VjTestContext* ctx, const char* format, va_list args);
void vj_test_log_impl(VjTestContext* ctx, const char* format, ...);

#define VJ_TEST_ASSERT_DECL(name, params) \
    void name##_core_impl params
VJ_TEST_ASSERT_DECL(vj_test_assert, (VjTestContext*, bool, const char*, const char*, int));
VJ_TEST_ASSERT_DECL(vj_test_assert_msg, (VjTestContext*, bool, const char*, const char*, int));
VJ_TEST_ASSERT_DECL(vj_test_assert_eq,
                    (VjTestContext*, int64_t, int64_t, const char*, const char*, const char*, int));
VJ_TEST_ASSERT_DECL(vj_test_assert_ne,
                    (VjTestContext*, int64_t, int64_t, const char*, const char*, const char*, int));
VJ_TEST_ASSERT_DECL(vj_test_assert_lt,
                    (VjTestContext*, int64_t, int64_t, const char*, const char*, const char*, int));
VJ_TEST_ASSERT_DECL(vj_test_assert_le,
                    (VjTestContext*, int64_t, int64_t, const char*, const char*, const char*, int));
VJ_TEST_ASSERT_DECL(vj_test_assert_gt,
                    (VjTestContext*, int64_t, int64_t, const char*, const char*, const char*, int));
VJ_TEST_ASSERT_DECL(vj_test_assert_ge,
                    (VjTestContext*, int64_t, int64_t, const char*, const char*, const char*, int));
VJ_TEST_ASSERT_DECL(vj_test_assert_null, (VjTestContext*, const void*, const char*, const char*, int));
VJ_TEST_ASSERT_DECL(vj_test_assert_not_null, (VjTestContext*, const void*, const char*, const char*, int));
VJ_TEST_ASSERT_DECL(vj_test_assert_str_eq,
                    (VjTestContext*, const char*, const char*, const char*, const char*, const char*, int));
VJ_TEST_ASSERT_DECL(vj_test_assert_str_ne,
                    (VjTestContext*, const char*, const char*, const char*, const char*, const char*, int));
VJ_TEST_ASSERT_DECL(vj_test_assert_str_contains,
                    (VjTestContext*, const char*, const char*, const char*, const char*, const char*, int));
VJ_TEST_ASSERT_DECL(vj_test_assert_str_starts,
                    (VjTestContext*, const char*, const char*, const char*, const char*, const char*, int));
VJ_TEST_ASSERT_DECL(vj_test_assert_str_ends,
                    (VjTestContext*, const char*, const char*, const char*, const char*, const char*, int));
VJ_TEST_ASSERT_DECL(vj_test_assert_mem_eq,
                    (VjTestContext*, const void*, const void*, size_t, const char*, const char*, const char*, int));
VJ_TEST_ASSERT_DECL(vj_test_assert_float_eq,
                    (VjTestContext*, double, double, double, const char*, const char*, const char*, int));
VJ_TEST_ASSERT_DECL(vj_test_assert_float_ne,
                    (VjTestContext*, double, double, double, const char*, const char*, const char*, int));
#undef VJ_TEST_ASSERT_DECL

VjTestResults* vj_test_suite_run_impl(VjTestSuite* suite);
VjTestResults* vj_test_suite_run_filtered_impl(VjTestSuite* suite, const char* filter);
VjTestResults* vj_test_suite_run_parallel_impl(VjTestSuite* suite, int num_threads);
VjTestConfig vj_test_config_default_impl(void);
VjTestResults* vj_test_suite_run_with_config_impl(VjTestSuite* suite,
                                                  const VjTestConfig* config);
VjTestStats vj_test_results_stats_impl(VjTestResults* results);
int vj_test_results_count_impl(VjTestResults* results);
const VjTestCaseInfo* vj_test_results_get_impl(VjTestResults* results, int index);
bool vj_test_results_all_passed_impl(VjTestResults* results);
void vj_test_results_print_impl(VjTestResults* results);
bool vj_test_results_export_junit_impl(VjTestResults* results, const char* filepath);
bool vj_test_results_export_json_impl(VjTestResults* results, const char* filepath);
void vj_test_results_free_impl(VjTestResults* results);

VjMock* vj_mock_create_impl(const char* name);
void vj_mock_free_impl(VjMock* mock);
VjMockCall* vj_mock_expect_impl(VjMock* mock, const char* func_name);
VjMockCall* vj_mock_with_int_impl(VjMockCall* call, int index, int64_t value);
VjMockCall* vj_mock_with_string_impl(VjMockCall* call, int index, const char* value);
VjMockCall* vj_mock_with_ptr_impl(VjMockCall* call, int index, const void* value);
VjMockCall* vj_mock_with_any_impl(VjMockCall* call, int index);
VjMockCall* vj_mock_returns_int_impl(VjMockCall* call, int64_t value);
VjMockCall* vj_mock_returns_ptr_impl(VjMockCall* call, void* value);
VjMockCall* vj_mock_times_impl(VjMockCall* call, int count);
VjMockCall* vj_mock_any_times_impl(VjMockCall* call);
void* vj_mock_call_impl(VjMock* mock, const char* func_name,
                        const void** args, int arg_count);
bool vj_mock_verify_impl(VjMock* mock, VjTestContext* ctx);
void vj_mock_reset_impl(VjMock* mock);

VjBenchmarkResult vj_benchmark_run_impl(const char* name, VjTestFunc func,
                                        VjTestContext* ctx, int iterations);
void vj_benchmark_print_impl(const VjBenchmarkResult* result);

} // namespace vj::testing

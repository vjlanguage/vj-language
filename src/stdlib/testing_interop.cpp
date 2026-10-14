#include "vj/testing_impl.hpp"

#define VJ_TEST_FACADE(ret, name, params, args) \
    ret name params { return vj::testing::name##_impl args; }
#define VJ_TEST_VOID_FACADE(name, params, args) \
    void name params { vj::testing::name##_impl args; }

VJ_TEST_FACADE(VjTestSuite*, vj_test_suite_create, (const char* name), (name))
VJ_TEST_VOID_FACADE(vj_test_suite_free, (VjTestSuite* suite), (suite))
VJ_TEST_VOID_FACADE(vj_test_suite_set_description,
                    (VjTestSuite* suite, const char* description), (suite, description))
VJ_TEST_VOID_FACADE(vj_test_suite_add,
                    (VjTestSuite* suite, const char* name, VjTestFunc func), (suite, name, func))
VJ_TEST_VOID_FACADE(vj_test_suite_add_with_desc,
                    (VjTestSuite* suite, const char* name, const char* description,
                     VjTestFunc func), (suite, name, description, func))
VJ_TEST_VOID_FACADE(vj_test_suite_add_parametric,
                    (VjTestSuite* suite, const char* name, VjTestFunc func,
                     VjTestParamFunc param_func), (suite, name, func, param_func))
VJ_TEST_VOID_FACADE(vj_test_suite_set_setup,
                    (VjTestSuite* suite, VjTestFixtureFunc setup), (suite, setup))
VJ_TEST_VOID_FACADE(vj_test_suite_set_teardown,
                    (VjTestSuite* suite, VjTestFixtureFunc teardown), (suite, teardown))
VJ_TEST_VOID_FACADE(vj_test_suite_set_before_each,
                    (VjTestSuite* suite, VjTestFixtureFunc before_each), (suite, before_each))
VJ_TEST_VOID_FACADE(vj_test_suite_set_after_each,
                    (VjTestSuite* suite, VjTestFixtureFunc after_each), (suite, after_each))
VJ_TEST_VOID_FACADE(vj_test_suite_add_child,
                    (VjTestSuite* parent, VjTestSuite* child), (parent, child))
VJ_TEST_FACADE(int, vj_test_suite_count, (VjTestSuite* suite), (suite))

VJ_TEST_FACADE(void*, vj_test_ctx_get_data, (VjTestContext* ctx), (ctx))
VJ_TEST_VOID_FACADE(vj_test_ctx_set_data, (VjTestContext* ctx, void* data), (ctx, data))
VJ_TEST_FACADE(void*, vj_test_ctx_get_param, (VjTestContext* ctx), (ctx))
VJ_TEST_FACADE(const char*, vj_test_ctx_get_name, (VjTestContext* ctx), (ctx))
VJ_TEST_VOID_FACADE(vj_test_skip,
                    (VjTestContext* ctx, const char* reason), (ctx, reason))
VJ_TEST_VOID_FACADE(vj_test_fail,
                    (VjTestContext* ctx, const char* message), (ctx, message))

void vj_test_log(VjTestContext* ctx, const char* format, ...) {
    va_list args;
    va_start(args, format);
    vj::testing::vj_test_log_v_impl(ctx, format, args);
    va_end(args);
}

#define VJ_TEST_ASSERT_FACADE(public_name, core_name, params, args) \
    void public_name params { vj::testing::core_name args; }
VJ_TEST_ASSERT_FACADE(vj_test_assert_impl, vj_test_assert_core_impl,
                     (VjTestContext* ctx, bool condition, const char* expr,
                      const char* file, int line), (ctx, condition, expr, file, line))
VJ_TEST_ASSERT_FACADE(vj_test_assert_msg_impl, vj_test_assert_msg_core_impl,
                     (VjTestContext* ctx, bool condition, const char* message,
                      const char* file, int line), (ctx, condition, message, file, line))
VJ_TEST_ASSERT_FACADE(vj_test_assert_eq_impl, vj_test_assert_eq_core_impl,
                     (VjTestContext* ctx, int64_t expected, int64_t actual,
                      const char* expected_expr, const char* actual_expr,
                      const char* file, int line),
                     (ctx, expected, actual, expected_expr, actual_expr, file, line))
VJ_TEST_ASSERT_FACADE(vj_test_assert_ne_impl, vj_test_assert_ne_core_impl,
                     (VjTestContext* ctx, int64_t a, int64_t b,
                      const char* a_expr, const char* b_expr, const char* file, int line),
                     (ctx, a, b, a_expr, b_expr, file, line))
VJ_TEST_ASSERT_FACADE(vj_test_assert_lt_impl, vj_test_assert_lt_core_impl,
                     (VjTestContext* ctx, int64_t a, int64_t b,
                      const char* a_expr, const char* b_expr, const char* file, int line),
                     (ctx, a, b, a_expr, b_expr, file, line))
VJ_TEST_ASSERT_FACADE(vj_test_assert_le_impl, vj_test_assert_le_core_impl,
                     (VjTestContext* ctx, int64_t a, int64_t b,
                      const char* a_expr, const char* b_expr, const char* file, int line),
                     (ctx, a, b, a_expr, b_expr, file, line))
VJ_TEST_ASSERT_FACADE(vj_test_assert_gt_impl, vj_test_assert_gt_core_impl,
                     (VjTestContext* ctx, int64_t a, int64_t b,
                      const char* a_expr, const char* b_expr, const char* file, int line),
                     (ctx, a, b, a_expr, b_expr, file, line))
VJ_TEST_ASSERT_FACADE(vj_test_assert_ge_impl, vj_test_assert_ge_core_impl,
                     (VjTestContext* ctx, int64_t a, int64_t b,
                      const char* a_expr, const char* b_expr, const char* file, int line),
                     (ctx, a, b, a_expr, b_expr, file, line))
VJ_TEST_ASSERT_FACADE(vj_test_assert_null_impl, vj_test_assert_null_core_impl,
                     (VjTestContext* ctx, const void* ptr, const char* expr,
                      const char* file, int line), (ctx, ptr, expr, file, line))
VJ_TEST_ASSERT_FACADE(vj_test_assert_not_null_impl, vj_test_assert_not_null_core_impl,
                     (VjTestContext* ctx, const void* ptr, const char* expr,
                      const char* file, int line), (ctx, ptr, expr, file, line))
#define VJ_TEST_STR_ASSERT(public_name, core_name) \
    VJ_TEST_ASSERT_FACADE(public_name, core_name, \
        (VjTestContext* ctx, const char* a, const char* b, const char* a_expr, \
         const char* b_expr, const char* file, int line), (ctx, a, b, a_expr, b_expr, file, line))
VJ_TEST_STR_ASSERT(vj_test_assert_str_eq_impl, vj_test_assert_str_eq_core_impl)
VJ_TEST_STR_ASSERT(vj_test_assert_str_ne_impl, vj_test_assert_str_ne_core_impl)
VJ_TEST_STR_ASSERT(vj_test_assert_str_contains_impl, vj_test_assert_str_contains_core_impl)
VJ_TEST_STR_ASSERT(vj_test_assert_str_starts_impl, vj_test_assert_str_starts_core_impl)
VJ_TEST_STR_ASSERT(vj_test_assert_str_ends_impl, vj_test_assert_str_ends_core_impl)
#undef VJ_TEST_STR_ASSERT
VJ_TEST_ASSERT_FACADE(vj_test_assert_mem_eq_impl, vj_test_assert_mem_eq_core_impl,
                     (VjTestContext* ctx, const void* expected, const void* actual, size_t size,
                      const char* expected_expr, const char* actual_expr,
                      const char* file, int line),
                     (ctx, expected, actual, size, expected_expr, actual_expr, file, line))
VJ_TEST_ASSERT_FACADE(vj_test_assert_float_eq_impl, vj_test_assert_float_eq_core_impl,
                     (VjTestContext* ctx, double expected, double actual, double epsilon,
                      const char* expected_expr, const char* actual_expr,
                      const char* file, int line),
                     (ctx, expected, actual, epsilon, expected_expr, actual_expr, file, line))
VJ_TEST_ASSERT_FACADE(vj_test_assert_float_ne_impl, vj_test_assert_float_ne_core_impl,
                     (VjTestContext* ctx, double a, double b, double epsilon,
                      const char* a_expr, const char* b_expr, const char* file, int line),
                     (ctx, a, b, epsilon, a_expr, b_expr, file, line))
#undef VJ_TEST_ASSERT_FACADE

VJ_TEST_FACADE(VjTestResults*, vj_test_suite_run, (VjTestSuite* suite), (suite))
VJ_TEST_FACADE(VjTestResults*, vj_test_suite_run_filtered,
               (VjTestSuite* suite, const char* filter), (suite, filter))
VJ_TEST_FACADE(VjTestResults*, vj_test_suite_run_parallel,
               (VjTestSuite* suite, int num_threads), (suite, num_threads))
VJ_TEST_FACADE(VjTestConfig, vj_test_config_default, (void), ())
VJ_TEST_FACADE(VjTestResults*, vj_test_suite_run_with_config,
               (VjTestSuite* suite, const VjTestConfig* config), (suite, config))
VJ_TEST_FACADE(VjTestStats, vj_test_results_stats, (VjTestResults* results), (results))
VJ_TEST_FACADE(int, vj_test_results_count, (VjTestResults* results), (results))
VJ_TEST_FACADE(const VjTestCaseInfo*, vj_test_results_get,
               (VjTestResults* results, int index), (results, index))
VJ_TEST_FACADE(bool, vj_test_results_all_passed, (VjTestResults* results), (results))
VJ_TEST_VOID_FACADE(vj_test_results_print, (VjTestResults* results), (results))
VJ_TEST_FACADE(bool, vj_test_results_export_junit,
               (VjTestResults* results, const char* filepath), (results, filepath))
VJ_TEST_FACADE(bool, vj_test_results_export_json,
               (VjTestResults* results, const char* filepath), (results, filepath))
VJ_TEST_VOID_FACADE(vj_test_results_free, (VjTestResults* results), (results))

VJ_TEST_FACADE(VjMock*, vj_mock_create, (const char* name), (name))
VJ_TEST_VOID_FACADE(vj_mock_free, (VjMock* mock), (mock))
VJ_TEST_FACADE(VjMockCall*, vj_mock_expect,
               (VjMock* mock, const char* func_name), (mock, func_name))
VJ_TEST_FACADE(VjMockCall*, vj_mock_with_int,
               (VjMockCall* call, int index, int64_t value), (call, index, value))
VJ_TEST_FACADE(VjMockCall*, vj_mock_with_string,
               (VjMockCall* call, int index, const char* value), (call, index, value))
VJ_TEST_FACADE(VjMockCall*, vj_mock_with_ptr,
               (VjMockCall* call, int index, const void* value), (call, index, value))
VJ_TEST_FACADE(VjMockCall*, vj_mock_with_any, (VjMockCall* call, int index), (call, index))
VJ_TEST_FACADE(VjMockCall*, vj_mock_returns_int,
               (VjMockCall* call, int64_t value), (call, value))
VJ_TEST_FACADE(VjMockCall*, vj_mock_returns_ptr,
               (VjMockCall* call, void* value), (call, value))
VJ_TEST_FACADE(VjMockCall*, vj_mock_times,
               (VjMockCall* call, int count), (call, count))
VJ_TEST_FACADE(VjMockCall*, vj_mock_any_times, (VjMockCall* call), (call))
VJ_TEST_FACADE(void*, vj_mock_call,
               (VjMock* mock, const char* func_name, const void** args, int arg_count),
               (mock, func_name, args, arg_count))
VJ_TEST_FACADE(bool, vj_mock_verify,
               (VjMock* mock, VjTestContext* ctx), (mock, ctx))
VJ_TEST_VOID_FACADE(vj_mock_reset, (VjMock* mock), (mock))

VJ_TEST_FACADE(VjBenchmarkResult, vj_benchmark_run,
               (const char* name, VjTestFunc func, VjTestContext* ctx, int iterations),
               (name, func, ctx, iterations))
VJ_TEST_VOID_FACADE(vj_benchmark_print,
                    (const VjBenchmarkResult* result), (result))

#undef VJ_TEST_FACADE
#undef VJ_TEST_VOID_FACADE

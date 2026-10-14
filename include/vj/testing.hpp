/**
 * @file testing.h
 * @brief VJ Testing Framework
 * 
 * A comprehensive testing framework for VJ language programs.
 * Supports test suites, assertions, mocking, fixtures, and reporting.
 * 
 * Usage:
 * @code
 * VjTestSuite* suite = vj_test_suite_create("MyTests");
 * vj_test_suite_add(suite, "test_addition", test_addition);
 * vj_test_suite_add(suite, "test_subtraction", test_subtraction);
 * VjTestResults* results = vj_test_suite_run(suite);
 * vj_test_results_print(results);
 * vj_test_results_free(results);
 * vj_test_suite_free(suite);
 * @endcode
 */

#ifndef VJ_TESTING_HPP
#define VJ_TESTING_HPP

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// ============================================================================
// Forward Declarations
// ============================================================================

struct VjTestSuite;
struct VjTestCase;
struct VjTestContext;
struct VjTestResults;
struct VjTestReporter;
struct VjMock;
struct VjMockCall;

// ============================================================================
// Test Function Types
// ============================================================================

/**
 * @brief Test function signature
 * @param ctx Test context for assertions and utilities
 */
using VjTestFunc = void(VjTestContext* ctx);

/**
 * @brief Setup/teardown function signature
 * @param ctx Test context
 */
using VjTestFixtureFunc = void(VjTestContext* ctx);

/**
 * @brief Parametric test data generator
 * @param index Parameter index
 * @param out_data Output parameter data
 * @return true if more data available, false otherwise
 */
using VjTestParamFunc = bool(int index, void** out_data);

// ============================================================================
// Test Status
// ============================================================================

enum class VjTestStatus : int {
    Pending,
    Running,
    Passed,
    Failed,
    Skipped,
    Error,
};
inline constexpr VjTestStatus VJ_TEST_PENDING = VjTestStatus::Pending;
inline constexpr VjTestStatus VJ_TEST_RUNNING = VjTestStatus::Running;
inline constexpr VjTestStatus VJ_TEST_PASSED = VjTestStatus::Passed;
inline constexpr VjTestStatus VJ_TEST_FAILED = VjTestStatus::Failed;
inline constexpr VjTestStatus VJ_TEST_SKIPPED = VjTestStatus::Skipped;
inline constexpr VjTestStatus VJ_TEST_ERROR = VjTestStatus::Error;

// ============================================================================
// Assertion Types
// ============================================================================

enum class VjAssertType : int {
    True,
    False,
    Equal,
    NotEqual,
    Less,
    LessEqual,
    Greater,
    GreaterEqual,
    Null,
    NotNull,
    StringEqual,
    StringNotEqual,
    StringContains,
    StringStartsWith,
    StringEndsWith,
    MemoryEqual,
    FloatEqual,
    FloatNotEqual,
    Throws,
    NoThrow,
};
inline constexpr VjAssertType VJ_ASSERT_TRUE = VjAssertType::True;
inline constexpr VjAssertType VJ_ASSERT_FALSE = VjAssertType::False;
inline constexpr VjAssertType VJ_ASSERT_EQ = VjAssertType::Equal;
inline constexpr VjAssertType VJ_ASSERT_NE = VjAssertType::NotEqual;
inline constexpr VjAssertType VJ_ASSERT_LT = VjAssertType::Less;
inline constexpr VjAssertType VJ_ASSERT_LE = VjAssertType::LessEqual;
inline constexpr VjAssertType VJ_ASSERT_GT = VjAssertType::Greater;
inline constexpr VjAssertType VJ_ASSERT_GE = VjAssertType::GreaterEqual;
inline constexpr VjAssertType VJ_ASSERT_NULL = VjAssertType::Null;
inline constexpr VjAssertType VJ_ASSERT_NOT_NULL = VjAssertType::NotNull;
inline constexpr VjAssertType VJ_ASSERT_STR_EQ = VjAssertType::StringEqual;
inline constexpr VjAssertType VJ_ASSERT_STR_NE = VjAssertType::StringNotEqual;
inline constexpr VjAssertType VJ_ASSERT_STR_CONTAINS = VjAssertType::StringContains;
inline constexpr VjAssertType VJ_ASSERT_STR_STARTS_WITH = VjAssertType::StringStartsWith;
inline constexpr VjAssertType VJ_ASSERT_STR_ENDS_WITH = VjAssertType::StringEndsWith;
inline constexpr VjAssertType VJ_ASSERT_MEM_EQ = VjAssertType::MemoryEqual;
inline constexpr VjAssertType VJ_ASSERT_FLOAT_EQ = VjAssertType::FloatEqual;
inline constexpr VjAssertType VJ_ASSERT_FLOAT_NE = VjAssertType::FloatNotEqual;
inline constexpr VjAssertType VJ_ASSERT_THROWS = VjAssertType::Throws;
inline constexpr VjAssertType VJ_ASSERT_NO_THROW = VjAssertType::NoThrow;

// ============================================================================
// Test Case Information
// ============================================================================

/**
 * @brief Information about a single test case
 */
struct VjTestCaseInfo {
    const char* name;           /**< Test name */
    const char* description;    /**< Optional description */
    VjTestStatus status;        /**< Test result status */
    double duration_ms;         /**< Execution time in milliseconds */
    const char* failure_file;   /**< File where failure occurred */
    int failure_line;           /**< Line where failure occurred */
    char* failure_message;      /**< Failure message */
    int assertion_count;        /**< Number of assertions made */
    int assertion_passed;       /**< Number of assertions passed */
};

/**
 * @brief Test suite statistics
 */
struct VjTestStats {
    int total;                  /**< Total tests */
    int passed;                 /**< Passed tests */
    int failed;                 /**< Failed tests */
    int skipped;               /**< Skipped tests */
    int errors;                /**< Tests with errors */
    double total_duration_ms;   /**< Total execution time */
};

// ============================================================================
// Test Suite API
// ============================================================================

/**
 * @brief Create a new test suite
 * @param name Suite name
 * @return New test suite
 */
VjTestSuite* vj_test_suite_create(const char* name);

/**
 * @brief Free a test suite
 * @param suite Suite to free
 */
void vj_test_suite_free(VjTestSuite* suite);

/**
 * @brief Set suite description
 * @param suite Test suite
 * @param description Suite description
 */
void vj_test_suite_set_description(VjTestSuite* suite, const char* description);

/**
 * @brief Add a test case to the suite
 * @param suite Test suite
 * @param name Test name
 * @param func Test function
 */
void vj_test_suite_add(VjTestSuite* suite, const char* name, VjTestFunc* func);

/**
 * @brief Add a test with description
 * @param suite Test suite
 * @param name Test name
 * @param description Test description
 * @param func Test function
 */
void vj_test_suite_add_with_desc(VjTestSuite* suite, const char* name,
                                  const char* description, VjTestFunc* func);

/**
 * @brief Add a parametric test
 * @param suite Test suite
 * @param name Base test name
 * @param func Test function
 * @param param_func Parameter generator
 */
void vj_test_suite_add_parametric(VjTestSuite* suite, const char* name,
                                   VjTestFunc* func, VjTestParamFunc* param_func);

/**
 * @brief Set suite-level setup function
 * @param suite Test suite
 * @param setup Setup function called before all tests
 */
void vj_test_suite_set_setup(VjTestSuite* suite, VjTestFixtureFunc* setup);

/**
 * @brief Set suite-level teardown function
 * @param suite Test suite
 * @param teardown Teardown function called after all tests
 */
void vj_test_suite_set_teardown(VjTestSuite* suite, VjTestFixtureFunc* teardown);

/**
 * @brief Set per-test setup function
 * @param suite Test suite
 * @param before_each Setup function called before each test
 */
void vj_test_suite_set_before_each(VjTestSuite* suite, VjTestFixtureFunc* before_each);

/**
 * @brief Set per-test teardown function
 * @param suite Test suite
 * @param after_each Teardown function called after each test
 */
void vj_test_suite_set_after_each(VjTestSuite* suite, VjTestFixtureFunc* after_each);

/**
 * @brief Add a child suite (nested suites)
 * @param parent Parent suite
 * @param child Child suite
 */
void vj_test_suite_add_child(VjTestSuite* parent, VjTestSuite* child);

/**
 * @brief Get number of tests in suite
 * @param suite Test suite
 * @return Number of tests
 */
int vj_test_suite_count(VjTestSuite* suite);

/**
 * @brief Run all tests in the suite
 * @param suite Test suite
 * @return Test results
 */
VjTestResults* vj_test_suite_run(VjTestSuite* suite);

/**
 * @brief Run tests matching a filter
 * @param suite Test suite
 * @param filter Filter pattern (supports * wildcards)
 * @return Test results
 */
VjTestResults* vj_test_suite_run_filtered(VjTestSuite* suite, const char* filter);

/**
 * @brief Run tests in parallel
 * @param suite Test suite
 * @param num_threads Number of threads (0 = auto)
 * @return Test results
 */
VjTestResults* vj_test_suite_run_parallel(VjTestSuite* suite, int num_threads);

// ============================================================================
// Test Context API
// ============================================================================

/**
 * @brief Get user data from context
 * @param ctx Test context
 * @return User data pointer
 */
void* vj_test_ctx_get_data(VjTestContext* ctx);

/**
 * @brief Set user data in context
 * @param ctx Test context
 * @param data User data pointer
 */
void vj_test_ctx_set_data(VjTestContext* ctx, void* data);

/**
 * @brief Get parameter data (for parametric tests)
 * @param ctx Test context
 * @return Parameter data
 */
void* vj_test_ctx_get_param(VjTestContext* ctx);

/**
 * @brief Get current test name
 * @param ctx Test context
 * @return Test name
 */
const char* vj_test_ctx_get_name(VjTestContext* ctx);

/**
 * @brief Skip the current test
 * @param ctx Test context
 * @param reason Skip reason
 */
void vj_test_skip(VjTestContext* ctx, const char* reason);

/**
 * @brief Fail the current test
 * @param ctx Test context
 * @param message Failure message
 */
void vj_test_fail(VjTestContext* ctx, const char* message);

/**
 * @brief Log a message during test
 * @param ctx Test context
 * @param format Printf-style format
 * @param ... Format arguments
 */
void vj_test_log(VjTestContext* ctx, const char* format, ...);

// ============================================================================
// Assertion Macros
// ============================================================================

/**
 * @brief Assert condition is true
 */
#define VJ_ASSERT(ctx, cond) \
    vj_test_assert_impl(ctx, (cond), #cond, __FILE__, __LINE__)

/**
 * @brief Assert condition is true with message
 */
#define VJ_ASSERT_MSG(ctx, cond, msg) \
    vj_test_assert_msg_impl(ctx, (cond), msg, __FILE__, __LINE__)

/**
 * @brief Assert values are equal
 */
#define VJ_ASSERT_EQ(ctx, expected, actual) \
    vj_test_assert_eq_impl(ctx, (int64_t)(expected), (int64_t)(actual), \
                           #expected, #actual, __FILE__, __LINE__)

/**
 * @brief Assert values are not equal
 */
#define VJ_ASSERT_NE(ctx, a, b) \
    vj_test_assert_ne_impl(ctx, (int64_t)(a), (int64_t)(b), \
                           #a, #b, __FILE__, __LINE__)

/**
 * @brief Assert a < b
 */
#define VJ_ASSERT_LT(ctx, a, b) \
    vj_test_assert_lt_impl(ctx, (int64_t)(a), (int64_t)(b), \
                           #a, #b, __FILE__, __LINE__)

/**
 * @brief Assert a <= b
 */
#define VJ_ASSERT_LE(ctx, a, b) \
    vj_test_assert_le_impl(ctx, (int64_t)(a), (int64_t)(b), \
                           #a, #b, __FILE__, __LINE__)

/**
 * @brief Assert a > b
 */
#define VJ_ASSERT_GT(ctx, a, b) \
    vj_test_assert_gt_impl(ctx, (int64_t)(a), (int64_t)(b), \
                           #a, #b, __FILE__, __LINE__)

/**
 * @brief Assert a >= b
 */
#define VJ_ASSERT_GE(ctx, a, b) \
    vj_test_assert_ge_impl(ctx, (int64_t)(a), (int64_t)(b), \
                           #a, #b, __FILE__, __LINE__)

/**
 * @brief Assert pointer is NULL
 */
#define VJ_ASSERT_NULL(ctx, ptr) \
    vj_test_assert_null_impl(ctx, (ptr), #ptr, __FILE__, __LINE__)

/**
 * @brief Assert pointer is not NULL
 */
#define VJ_ASSERT_NOT_NULL(ctx, ptr) \
    vj_test_assert_not_null_impl(ctx, (ptr), #ptr, __FILE__, __LINE__)

/**
 * @brief Assert strings are equal
 */
#define VJ_ASSERT_STR_EQ(ctx, expected, actual) \
    vj_test_assert_str_eq_impl(ctx, (expected), (actual), \
                                #expected, #actual, __FILE__, __LINE__)

/**
 * @brief Assert strings are not equal
 */
#define VJ_ASSERT_STR_NE(ctx, a, b) \
    vj_test_assert_str_ne_impl(ctx, (a), (b), #a, #b, __FILE__, __LINE__)

/**
 * @brief Assert string contains substring
 */
#define VJ_ASSERT_STR_CONTAINS(ctx, haystack, needle) \
    vj_test_assert_str_contains_impl(ctx, (haystack), (needle), \
                                      #haystack, #needle, __FILE__, __LINE__)

/**
 * @brief Assert string starts with prefix
 */
#define VJ_ASSERT_STR_STARTS_WITH(ctx, str, prefix) \
    vj_test_assert_str_starts_impl(ctx, (str), (prefix), \
                                    #str, #prefix, __FILE__, __LINE__)

/**
 * @brief Assert string ends with suffix
 */
#define VJ_ASSERT_STR_ENDS_WITH(ctx, str, suffix) \
    vj_test_assert_str_ends_impl(ctx, (str), (suffix), \
                                  #str, #suffix, __FILE__, __LINE__)

/**
 * @brief Assert memory blocks are equal
 */
#define VJ_ASSERT_MEM_EQ(ctx, expected, actual, size) \
    vj_test_assert_mem_eq_impl(ctx, (expected), (actual), (size), \
                                #expected, #actual, __FILE__, __LINE__)

/**
 * @brief Assert floating point values are equal (within epsilon)
 */
#define VJ_ASSERT_FLOAT_EQ(ctx, expected, actual, epsilon) \
    vj_test_assert_float_eq_impl(ctx, (expected), (actual), (epsilon), \
                                  #expected, #actual, __FILE__, __LINE__)

/**
 * @brief Assert floating point values are not equal
 */
#define VJ_ASSERT_FLOAT_NE(ctx, a, b, epsilon) \
    vj_test_assert_float_ne_impl(ctx, (a), (b), (epsilon), \
                                  #a, #b, __FILE__, __LINE__)

/**
 * @brief Assert true
 */
#define VJ_ASSERT_TRUE(ctx, cond) VJ_ASSERT(ctx, (cond))

/**
 * @brief Assert false
 */
#define VJ_ASSERT_FALSE(ctx, cond) VJ_ASSERT(ctx, !(cond))

// ============================================================================
// Assertion Implementation Functions
// ============================================================================

void vj_test_assert_impl(VjTestContext* ctx, bool condition,
                          const char* expr, const char* file, int line);

void vj_test_assert_msg_impl(VjTestContext* ctx, bool condition,
                              const char* message, const char* file, int line);

void vj_test_assert_eq_impl(VjTestContext* ctx, int64_t expected, int64_t actual,
                             const char* expected_expr, const char* actual_expr,
                             const char* file, int line);

void vj_test_assert_ne_impl(VjTestContext* ctx, int64_t a, int64_t b,
                             const char* a_expr, const char* b_expr,
                             const char* file, int line);

void vj_test_assert_lt_impl(VjTestContext* ctx, int64_t a, int64_t b,
                             const char* a_expr, const char* b_expr,
                             const char* file, int line);

void vj_test_assert_le_impl(VjTestContext* ctx, int64_t a, int64_t b,
                             const char* a_expr, const char* b_expr,
                             const char* file, int line);

void vj_test_assert_gt_impl(VjTestContext* ctx, int64_t a, int64_t b,
                             const char* a_expr, const char* b_expr,
                             const char* file, int line);

void vj_test_assert_ge_impl(VjTestContext* ctx, int64_t a, int64_t b,
                             const char* a_expr, const char* b_expr,
                             const char* file, int line);

void vj_test_assert_null_impl(VjTestContext* ctx, const void* ptr,
                               const char* expr, const char* file, int line);

void vj_test_assert_not_null_impl(VjTestContext* ctx, const void* ptr,
                                   const char* expr, const char* file, int line);

void vj_test_assert_str_eq_impl(VjTestContext* ctx,
                                 const char* expected, const char* actual,
                                 const char* expected_expr, const char* actual_expr,
                                 const char* file, int line);

void vj_test_assert_str_ne_impl(VjTestContext* ctx,
                                 const char* a, const char* b,
                                 const char* a_expr, const char* b_expr,
                                 const char* file, int line);

void vj_test_assert_str_contains_impl(VjTestContext* ctx,
                                       const char* haystack, const char* needle,
                                       const char* haystack_expr, const char* needle_expr,
                                       const char* file, int line);

void vj_test_assert_str_starts_impl(VjTestContext* ctx,
                                     const char* str, const char* prefix,
                                     const char* str_expr, const char* prefix_expr,
                                     const char* file, int line);

void vj_test_assert_str_ends_impl(VjTestContext* ctx,
                                   const char* str, const char* suffix,
                                   const char* str_expr, const char* suffix_expr,
                                   const char* file, int line);

void vj_test_assert_mem_eq_impl(VjTestContext* ctx,
                                 const void* expected, const void* actual, size_t size,
                                 const char* expected_expr, const char* actual_expr,
                                 const char* file, int line);

void vj_test_assert_float_eq_impl(VjTestContext* ctx,
                                   double expected, double actual, double epsilon,
                                   const char* expected_expr, const char* actual_expr,
                                   const char* file, int line);

void vj_test_assert_float_ne_impl(VjTestContext* ctx,
                                   double a, double b, double epsilon,
                                   const char* a_expr, const char* b_expr,
                                   const char* file, int line);

// ============================================================================
// Test Results API
// ============================================================================

/**
 * @brief Get test statistics
 * @param results Test results
 * @return Test statistics
 */
VjTestStats vj_test_results_stats(VjTestResults* results);

/**
 * @brief Get number of test cases
 * @param results Test results
 * @return Number of test cases
 */
int vj_test_results_count(VjTestResults* results);

/**
 * @brief Get test case info by index
 * @param results Test results
 * @param index Test index
 * @return Test case info (NULL if invalid index)
 */
const VjTestCaseInfo* vj_test_results_get(VjTestResults* results, int index);

/**
 * @brief Check if all tests passed
 * @param results Test results
 * @return true if all tests passed
 */
bool vj_test_results_all_passed(VjTestResults* results);

/**
 * @brief Print results to stdout
 * @param results Test results
 */
void vj_test_results_print(VjTestResults* results);

/**
 * @brief Export results to JUnit XML format
 * @param results Test results
 * @param filepath Output file path
 * @return true on success
 */
bool vj_test_results_export_junit(VjTestResults* results, const char* filepath);

/**
 * @brief Export results to JSON format
 * @param results Test results
 * @param filepath Output file path
 * @return true on success
 */
bool vj_test_results_export_json(VjTestResults* results, const char* filepath);

/**
 * @brief Free test results
 * @param results Test results
 */
void vj_test_results_free(VjTestResults* results);

// ============================================================================
// Mock API
// ============================================================================

/**
 * @brief Create a mock object
 * @param name Mock name (for debugging)
 * @return New mock object
 */
VjMock* vj_mock_create(const char* name);

/**
 * @brief Free a mock object
 * @param mock Mock to free
 */
void vj_mock_free(VjMock* mock);

/**
 * @brief Expect a function call
 * @param mock Mock object
 * @param func_name Function name
 * @return Mock call object for further configuration
 */
VjMockCall* vj_mock_expect(VjMock* mock, const char* func_name);

/**
 * @brief Set expected argument (integer)
 * @param call Mock call
 * @param index Argument index
 * @param value Expected value
 * @return Mock call for chaining
 */
VjMockCall* vj_mock_with_int(VjMockCall* call, int index, int64_t value);

/**
 * @brief Set expected argument (string)
 * @param call Mock call
 * @param index Argument index
 * @param value Expected value
 * @return Mock call for chaining
 */
VjMockCall* vj_mock_with_string(VjMockCall* call, int index, const char* value);

/**
 * @brief Set expected argument (pointer)
 * @param call Mock call
 * @param index Argument index
 * @param value Expected value
 * @return Mock call for chaining
 */
VjMockCall* vj_mock_with_ptr(VjMockCall* call, int index, const void* value);

/**
 * @brief Accept any value for argument
 * @param call Mock call
 * @param index Argument index
 * @return Mock call for chaining
 */
VjMockCall* vj_mock_with_any(VjMockCall* call, int index);

/**
 * @brief Set return value (integer)
 * @param call Mock call
 * @param value Return value
 * @return Mock call for chaining
 */
VjMockCall* vj_mock_returns_int(VjMockCall* call, int64_t value);

/**
 * @brief Set return value (pointer)
 * @param call Mock call
 * @param value Return value
 * @return Mock call for chaining
 */
VjMockCall* vj_mock_returns_ptr(VjMockCall* call, void* value);

/**
 * @brief Set number of expected calls
 * @param call Mock call
 * @param count Expected call count
 * @return Mock call for chaining
 */
VjMockCall* vj_mock_times(VjMockCall* call, int count);

/**
 * @brief Allow any number of calls
 * @param call Mock call
 * @return Mock call for chaining
 */
VjMockCall* vj_mock_any_times(VjMockCall* call);

/**
 * @brief Record a call to the mock
 * @param mock Mock object
 * @param func_name Function name
 * @param args Argument array
 * @param arg_count Argument count
 * @return Return value configured for this call
 */
void* vj_mock_call(VjMock* mock, const char* func_name,
                   const void** args, int arg_count);

/**
 * @brief Verify all expectations were met
 * @param mock Mock object
 * @param ctx Test context (for reporting failures)
 * @return true if all expectations met
 */
bool vj_mock_verify(VjMock* mock, VjTestContext* ctx);

/**
 * @brief Reset mock state
 * @param mock Mock object
 */
void vj_mock_reset(VjMock* mock);

// ============================================================================
// Test Runner Configuration
// ============================================================================

struct VjTestConfig {
    bool verbose;               /**< Verbose output */
    bool fail_fast;             /**< Stop on first failure */
    bool shuffle;              /**< Randomize test order */
    bool parallel;             /**< Run tests in parallel */
    int num_threads;           /**< Number of parallel threads */
    int timeout_ms;            /**< Per-test timeout (0 = no timeout) */
    const char* filter;        /**< Test filter pattern */
    const char* output_format; /**< Output format (text, json, junit) */
    const char* output_file;   /**< Output file path */
    uint32_t seed;             /**< Random seed for shuffle */
};

/**
 * @brief Get default test configuration
 * @return Default configuration
 */
VjTestConfig vj_test_config_default(void);

/**
 * @brief Run suite with configuration
 * @param suite Test suite
 * @param config Test configuration
 * @return Test results
 */
VjTestResults* vj_test_suite_run_with_config(VjTestSuite* suite, 
                                              const VjTestConfig* config);

// ============================================================================
// Benchmark API
// ============================================================================

struct VjBenchmarkResult {
    const char* name;          /**< Benchmark name */
    int iterations;            /**< Number of iterations */
    double total_time_ms;      /**< Total time in milliseconds */
    double mean_time_ns;       /**< Mean time per iteration in nanoseconds */
    double min_time_ns;        /**< Minimum time */
    double max_time_ns;        /**< Maximum time */
    double std_dev_ns;         /**< Standard deviation */
    double ops_per_sec;        /**< Operations per second */
};

/**
 * @brief Run a benchmark
 * @param name Benchmark name
 * @param func Function to benchmark
 * @param ctx Test context
 * @param iterations Number of iterations (0 = auto)
 * @return Benchmark result
 */
VjBenchmarkResult vj_benchmark_run(const char* name, VjTestFunc* func,
                                    VjTestContext* ctx, int iterations);

/**
 * @brief Print benchmark result
 * @param result Benchmark result
 */
void vj_benchmark_print(const VjBenchmarkResult* result);

// ============================================================================
// Convenience Macros for Test Registration
// ============================================================================

/**
 * @brief Define a test function
 */
#define VJ_TEST(name) \
    static void name(VjTestContext* ctx)

/**
 * @brief Define a benchmark function
 */
#define VJ_TEST_BENCHMARK(name) \
    static void name(VjTestContext* ctx)

/**
 * @brief Register test in suite
 */
#define VJ_TEST_ADD(suite, func) \
    vj_test_suite_add(suite, #func, func)

/**
 * @brief Quick test suite runner
 */
#define VJ_TEST_MAIN(suite_name, ...) \
    int main(void) { \
        VjTestSuite* suite = vj_test_suite_create(suite_name); \
        __VA_ARGS__ \
        VjTestResults* results = vj_test_suite_run(suite); \
        bool passed = vj_test_results_all_passed(results); \
        vj_test_results_print(results); \
        vj_test_results_free(results); \
        vj_test_suite_free(suite); \
        return passed ? 0 : 1; \
    }

#endif /* VJ_TESTING_H */

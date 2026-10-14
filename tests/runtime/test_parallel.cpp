/**
 * @file test_parallel.cpp
 * @brief Tests for parallel collections and algorithms
 */

// The standalone parallel runner uses process-exit assertions while checking
// deliberately concurrent native operations.
// NOLINTBEGIN(concurrency-mt-unsafe)
// NOLINTBEGIN(readability-function-size)

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <cmath>

#include "vj/parallel.hpp"
#include "vj/parallel_view.hpp"
#include "vj/atomics.hpp"


// ============================================================================
// Test Framework
// ============================================================================

static int tests_run = 0;
static int tests_passed = 0;

#define TEST(name) [[maybe_unused]] static void test_##name(void)
#define RUN_TEST(name) do { \
    printf("Running %s... ", #name); \
    fflush(stdout); \
    test_##name(); \
    tests_run++; \
    tests_passed++; \
    printf("PASSED\n"); \
} while(0)

#define ASSERT(cond) do { \
    if (!(cond)) { \
        printf("FAILED\n  Assertion failed: %s\n  at %s:%d\n", \
               #cond, __FILE__, __LINE__); \
        std::abort(); \
    } \
} while(0)

#define ASSERT_EQ(expected, actual) do { \
    if ((expected) != (actual)) { \
        printf("FAILED\n  Expected %lld, got %lld\n  at %s:%d\n", \
               (long long)(expected), (long long)(actual), __FILE__, __LINE__); \
        std::abort(); \
    } \
} while(0)

#define ASSERT_DOUBLE_EQ(expected, actual, epsilon) do { \
    if (fabs((expected) - (actual)) > (epsilon)) { \
        printf("FAILED\n  Expected %f, got %f\n  at %s:%d\n", \
               (double)(expected), (double)(actual), __FILE__, __LINE__); \
        std::abort(); \
    } \
} while(0)

#define ASSERT_NOT_NULL(ptr) ASSERT((ptr) != nullptr)
#define ASSERT_NULL(ptr) ASSERT((ptr) == nullptr)

// ============================================================================
// Configuration Tests
// ============================================================================

TEST(default_config) {
    VjParallelConfig const config = vj_parallel_default_config();
    ASSERT_EQ(0, config.num_threads);  // Auto-detect
    ASSERT(config.min_chunk_size > 0);
    ASSERT(config.max_chunk_size >= config.min_chunk_size);
    ASSERT(config.work_stealing);
}

TEST(context_create_destroy) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    ASSERT_NOT_NULL(ctx);
    vj_parallel_destroy(ctx);
}

TEST(global_context) {
    VjParallelContext const* ctx1 = vj_parallel_global();
    ASSERT_NOT_NULL(ctx1);

    VjParallelContext const* ctx2 = vj_parallel_global();
    ASSERT_EQ(ctx1, ctx2);  // Same instance
}

// ============================================================================
// Array Tests
// ============================================================================

TEST(parray_create) {
    int64_t data[] = {1, 2, 3, 4, 5};
    VjParallelArray* arr = vj_parray_create(data, 5, sizeof(int64_t));
    ASSERT_NOT_NULL(arr);
    ASSERT_EQ(5, vj_parray_count(arr));
    
    // Verify data was copied
    int64_t const* arr_data = static_cast<int64_t*>(vj_parray_data(arr));
    for (int i = 0; i < 5; i++) {
        ASSERT_EQ(i + 1, arr_data[i]);
    }
    
    vj_parray_destroy(arr);
}

TEST(parray_typed_view_and_guard) {
    int64_t data[] = {1, 2, 3, 4, 5};
    vj::ParallelArrayGuard guard(vj_parray_create(data, 5, sizeof(int64_t)));
    ASSERT(guard);

    const vj::ParallelArrayView view = guard.view();
    ASSERT(view);
    ASSERT_EQ(5, view.count());
    ASSERT_EQ(sizeof(int64_t), view.element_size());
    ASSERT_EQ(5 * sizeof(int64_t), view.byte_size());
    ASSERT(view.owns_data());
    ASSERT_EQ(5, view.bytes().size() / sizeof(int64_t));
    const std::span<const int64_t> values = view.values<int64_t>();
    ASSERT_EQ(5, values.size());
    ASSERT_EQ(1, values[0]);
    ASSERT_EQ(5, values[4]);
    ASSERT(view.values<float>().empty());

    vj::ParallelArrayGuard moved(std::move(guard));
    ASSERT(!guard);
    ASSERT(moved);
}

TEST(parray_wrap) {
    int64_t data[] = {10, 20, 30};
    VjParallelArray* arr = vj_parray_wrap(data, 3, sizeof(int64_t));
    ASSERT_NOT_NULL(arr);
    ASSERT_EQ(3, vj_parray_count(arr));
    ASSERT_EQ(data, vj_parray_data(arr));  // Same pointer
    
    vj_parray_destroy(arr);  // Should not free data
    
    // Verify data still accessible
    ASSERT_EQ(10, data[0]);
}

TEST(parray_alloc) {
    VjParallelArray* arr = vj_parray_alloc(100, sizeof(double));
    ASSERT_NOT_NULL(arr);
    ASSERT_EQ(100, vj_parray_count(arr));
    
    // Should be zeroed
    double const* data = static_cast<double*>(vj_parray_data(arr));
    for (int i = 0; i < 100; i++) {
        ASSERT_DOUBLE_EQ(0.0, data[i], 1e-10);
    }
    
    vj_parray_destroy(arr);
}

TEST(parray_get) {
    int64_t data[] = {100, 200, 300, 400};
    VjParallelArray* arr = vj_parray_create(data, 4, sizeof(int64_t));

    int64_t const* elem0 = static_cast<int64_t*>(vj_parray_get(arr, 0));
    int64_t const* elem2 = static_cast<int64_t*>(vj_parray_get(arr, 2));

    ASSERT_EQ(100, *elem0);
    ASSERT_EQ(300, *elem2);
    
    // Out of bounds
    ASSERT_NULL(vj_parray_get(arr, 10));
    
    vj_parray_destroy(arr);
}

// ============================================================================
// Parallel Map Tests
// ============================================================================

static void double_value(void* input, void* output, void* user_data) {
    (void)user_data;
    *(int64_t*)output = *(int64_t*)input * 2;
}

TEST(parallel_map) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    VjParallelArray* input = vj_parray_create(data, 10, sizeof(int64_t));
    VjParallelArray* output = vj_parray_alloc(10, sizeof(int64_t));
    
    ASSERT(vj_parallel_map(ctx, input, output, double_value, nullptr));

    int64_t const* result = static_cast<int64_t*>(vj_parray_data(output));
    for (int i = 0; i < 10; i++) {
        ASSERT_EQ(static_cast<int64_t>(i + 1) * 2, result[i]);
    }
    
    vj_parray_destroy(input);
    vj_parray_destroy(output);
    vj_parallel_destroy(ctx);
}

static void square_value(void* input, void* output, void* user_data) {
    (void)user_data;
    int64_t const val = *(int64_t*)input;
    *(int64_t*)output = val * val;
}

TEST(parallel_map_inplace) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[] = {1, 2, 3, 4, 5};
    VjParallelArray* arr = vj_parray_create(data, 5, sizeof(int64_t));
    
    ASSERT(vj_parallel_map_inplace(ctx, arr, square_value, nullptr));

    int64_t const* result = static_cast<int64_t*>(vj_parray_data(arr));
    int64_t const expected[] = {1, 4, 9, 16, 25};
    for (int i = 0; i < 5; i++) {
        ASSERT_EQ(expected[i], result[i]);
    }
    
    vj_parray_destroy(arr);
    vj_parallel_destroy(ctx);
}

TEST(parallel_map_large) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());

    size_t const n = 10000;
    VjParallelArray* input = vj_parray_alloc(n, sizeof(int64_t));
    VjParallelArray* output = vj_parray_alloc(n, sizeof(int64_t));
    
    // Fill with 1..n
    int64_t* data = static_cast<int64_t*>(vj_parray_data(input));
    for (size_t i = 0; i < n; i++) {
        data[i] = static_cast<int64_t>(i) + 1;
    }
    
    ASSERT(vj_parallel_map(ctx, input, output, double_value, nullptr));

    int64_t const* result = static_cast<int64_t*>(vj_parray_data(output));
    for (size_t i = 0; i < n; i++) {
        ASSERT_EQ((int64_t)(i + 1) * 2, result[i]);
    }
    
    vj_parray_destroy(input);
    vj_parray_destroy(output);
    vj_parallel_destroy(ctx);
}

// ============================================================================
// Parallel Filter Tests
// ============================================================================

static bool is_even(const void* element, void* user_data) {
    (void)user_data;
    return (*(const int64_t*)element % 2) == 0;
}

TEST(parallel_filter) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    VjParallelArray* input = vj_parray_create(data, 10, sizeof(int64_t));
    
    VjParallelArray* filtered = vj_parallel_filter(ctx, input, is_even, nullptr);
    ASSERT_NOT_NULL(filtered);
    ASSERT_EQ(5, vj_parray_count(filtered));

    int64_t const* result = static_cast<int64_t*>(vj_parray_data(filtered));
    ASSERT_EQ(2, result[0]);
    ASSERT_EQ(4, result[1]);
    ASSERT_EQ(6, result[2]);
    ASSERT_EQ(8, result[3]);
    ASSERT_EQ(10, result[4]);
    
    vj_parray_destroy(input);
    vj_parray_destroy(filtered);
    vj_parallel_destroy(ctx);
}

static bool greater_than(const void* element, void* user_data) {
    int64_t const threshold = *(int64_t*)user_data;
    return *(const int64_t*)element > threshold;
}

TEST(parallel_filter_with_userdata) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[] = {1, 5, 10, 15, 20, 25, 30};
    VjParallelArray* input = vj_parray_create(data, 7, sizeof(int64_t));
    
    int64_t threshold = 12;
    VjParallelArray* filtered = vj_parallel_filter(ctx, input, greater_than, &threshold);
    ASSERT_NOT_NULL(filtered);
    ASSERT_EQ(4, vj_parray_count(filtered));

    int64_t const* result = static_cast<int64_t*>(vj_parray_data(filtered));
    ASSERT_EQ(15, result[0]);
    ASSERT_EQ(20, result[1]);
    ASSERT_EQ(25, result[2]);
    ASSERT_EQ(30, result[3]);
    
    vj_parray_destroy(input);
    vj_parray_destroy(filtered);
    vj_parallel_destroy(ctx);
}

TEST(parallel_count_if) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    VjParallelArray* arr = vj_parray_create(data, 10, sizeof(int64_t));

    size_t const count = vj_parallel_count_if(ctx, arr, is_even, nullptr);
    ASSERT_EQ(5, count);
    
    vj_parray_destroy(arr);
    vj_parallel_destroy(ctx);
}

// ============================================================================
// Parallel Reduce Tests
// ============================================================================

static void sum_reduce(const void* left, const void* right, void* result, void* user_data) {
    (void)user_data;
    *(int64_t*)result = *(const int64_t*)left + *(const int64_t*)right;
}

TEST(parallel_reduce_sum) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[] = {1, 2, 3, 4, 5};
    VjParallelArray* arr = vj_parray_create(data, 5, sizeof(int64_t));
    
    int64_t initial = 0;
    int64_t result;
    
    ASSERT(vj_parallel_reduce(ctx, arr, &initial, &result, sum_reduce, nullptr));
    ASSERT_EQ(15, result);  // 1+2+3+4+5 = 15
    
    vj_parray_destroy(arr);
    vj_parallel_destroy(ctx);
}

static void max_reduce(const void* left, const void* right, void* result, void* user_data) {
    (void)user_data;
    int64_t const l = *(const int64_t*)left;
    int64_t const r = *(const int64_t*)right;
    *(int64_t*)result = l > r ? l : r;
}

TEST(parallel_reduce_max) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[] = {5, 3, 9, 1, 7, 2};
    VjParallelArray* arr = vj_parray_create(data, 6, sizeof(int64_t));
    
    int64_t initial = INT64_MIN;
    int64_t result;
    
    ASSERT(vj_parallel_reduce(ctx, arr, &initial, &result, max_reduce, nullptr));
    ASSERT_EQ(9, result);
    
    vj_parray_destroy(arr);
    vj_parallel_destroy(ctx);
}

// ============================================================================
// Parallel ForEach Tests
// ============================================================================

static VjAtomicInt64 foreach_sum;

static void accumulate(void* element, size_t index, void* user_data) {
    (void)index;
    (void)user_data;
    vj_atomic_int64_fetch_add(&foreach_sum, *(int64_t*)element, VJ_MO_RELAXED);
}

TEST(parallel_foreach) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    vj_atomic_int64_init(&foreach_sum, 0);
    
    int64_t data[] = {10, 20, 30, 40, 50};
    VjParallelArray* arr = vj_parray_create(data, 5, sizeof(int64_t));
    
    ASSERT(vj_parallel_foreach(ctx, arr, accumulate, nullptr));
    ASSERT_EQ(150, vj_atomic_int64_load(&foreach_sum, VJ_MO_RELAXED));
    
    vj_parray_destroy(arr);
    vj_parallel_destroy(ctx);
}

static VjAtomicInt64 for_counter;

static void increment_counter(size_t index, void* user_data) {
    (void)index;
    (void)user_data;
    vj_atomic_int64_fetch_add(&for_counter, 1, VJ_MO_RELAXED);
}

TEST(parallel_for) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    vj_atomic_int64_init(&for_counter, 0);
    
    ASSERT(vj_parallel_for(ctx, 0, 1000, increment_counter, nullptr));
    ASSERT_EQ(1000, vj_atomic_int64_load(&for_counter, VJ_MO_RELAXED));
    
    vj_parallel_destroy(ctx);
}

// ============================================================================
// Parallel Sort Tests
// ============================================================================

static int compare_int64(const void* a, const void* b, void* user_data) {
    (void)user_data;
    int64_t const va = *(const int64_t*)a;
    int64_t const vb = *(const int64_t*)b;
    return static_cast<int>(va > vb) - static_cast<int>(va < vb);
}

TEST(parallel_sort) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[] = {5, 2, 8, 1, 9, 3, 7, 4, 6, 0};
    VjParallelArray* arr = vj_parray_create(data, 10, sizeof(int64_t));
    
    ASSERT(vj_parallel_sort(ctx, arr, compare_int64, nullptr));

    int64_t const* result = static_cast<int64_t*>(vj_parray_data(arr));
    for (int i = 0; i < 10; i++) {
        ASSERT_EQ(i, result[i]);
    }
    
    vj_parray_destroy(arr);
    vj_parallel_destroy(ctx);
}

TEST(parallel_is_sorted) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t sorted[] = {1, 2, 3, 4, 5};
    int64_t unsorted[] = {1, 3, 2, 4, 5};
    
    VjParallelArray* arr1 = vj_parray_create(sorted, 5, sizeof(int64_t));
    VjParallelArray* arr2 = vj_parray_create(unsorted, 5, sizeof(int64_t));
    
    ASSERT(vj_parallel_is_sorted(ctx, arr1, compare_int64, nullptr));
    ASSERT(!vj_parallel_is_sorted(ctx, arr2, compare_int64, nullptr));
    
    vj_parray_destroy(arr1);
    vj_parray_destroy(arr2);
    vj_parallel_destroy(ctx);
}

// ============================================================================
// Parallel Search Tests
// ============================================================================

static bool equals_target(const void* element, void* user_data) {
    int64_t const target = *(int64_t*)user_data;
    return *(const int64_t*)element == target;
}

TEST(parallel_find_if) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[] = {10, 20, 30, 40, 50};
    VjParallelArray* arr = vj_parray_create(data, 5, sizeof(int64_t));
    
    int64_t target = 30;
    size_t idx = vj_parallel_find_if(ctx, arr, equals_target, &target);
    ASSERT_EQ(2, idx);
    
    target = 100;
    idx = vj_parallel_find_if(ctx, arr, equals_target, &target);
    ASSERT_EQ(SIZE_MAX, idx);
    
    vj_parray_destroy(arr);
    vj_parallel_destroy(ctx);
}

TEST(parallel_any_of) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[] = {1, 3, 5, 7, 9};  // All odd
    VjParallelArray* arr = vj_parray_create(data, 5, sizeof(int64_t));
    
    ASSERT(!vj_parallel_any_of(ctx, arr, is_even, nullptr));
    
    int64_t data2[] = {1, 2, 3, 5, 7};  // Has one even
    VjParallelArray* arr2 = vj_parray_create(data2, 5, sizeof(int64_t));
    
    ASSERT(vj_parallel_any_of(ctx, arr2, is_even, nullptr));
    
    vj_parray_destroy(arr);
    vj_parray_destroy(arr2);
    vj_parallel_destroy(ctx);
}

TEST(parallel_all_of) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[] = {2, 4, 6, 8, 10};  // All even
    VjParallelArray* arr = vj_parray_create(data, 5, sizeof(int64_t));
    
    ASSERT(vj_parallel_all_of(ctx, arr, is_even, nullptr));
    
    int64_t data2[] = {2, 4, 5, 8, 10};  // One odd
    VjParallelArray* arr2 = vj_parray_create(data2, 5, sizeof(int64_t));
    
    ASSERT(!vj_parallel_all_of(ctx, arr2, is_even, nullptr));
    
    vj_parray_destroy(arr);
    vj_parray_destroy(arr2);
    vj_parallel_destroy(ctx);
}

TEST(parallel_none_of) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[] = {1, 3, 5, 7, 9};  // All odd
    VjParallelArray* arr = vj_parray_create(data, 5, sizeof(int64_t));
    
    ASSERT(vj_parallel_none_of(ctx, arr, is_even, nullptr));
    
    vj_parray_destroy(arr);
    vj_parallel_destroy(ctx);
}

// ============================================================================
// Parallel Generate Tests
// ============================================================================

static void generate_square(size_t index, void* output, void* user_data) {
    (void)user_data;
    *(int64_t*)output = static_cast<int64_t>(index) * static_cast<int64_t>(index);
}

TEST(parallel_generate) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    VjParallelArray* arr = vj_parray_alloc(10, sizeof(int64_t));
    
    ASSERT(vj_parallel_generate(ctx, arr, generate_square, nullptr));

    int64_t const* data = static_cast<int64_t*>(vj_parray_data(arr));
    for (size_t i = 0; i < 10; i++) {
        ASSERT_EQ((int64_t)(i * i), data[i]);
    }
    
    vj_parray_destroy(arr);
    vj_parallel_destroy(ctx);
}

TEST(parallel_fill) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    VjParallelArray* arr = vj_parray_alloc(100, sizeof(int64_t));
    int64_t value = 42;
    
    ASSERT(vj_parallel_fill(ctx, arr, &value));

    int64_t const* data = static_cast<int64_t*>(vj_parray_data(arr));
    for (size_t i = 0; i < 100; i++) {
        ASSERT_EQ(42, data[i]);
    }
    
    vj_parray_destroy(arr);
    vj_parallel_destroy(ctx);
}

TEST(parallel_iota) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    VjParallelArray* arr = vj_parray_alloc(10, sizeof(int64_t));
    
    ASSERT(vj_parallel_iota(ctx, arr, 100));

    int64_t const* data = static_cast<int64_t*>(vj_parray_data(arr));
    for (size_t i = 0; i < 10; i++) {
        ASSERT_EQ(100 + (int64_t)i, data[i]);
    }
    
    vj_parray_destroy(arr);
    vj_parallel_destroy(ctx);
}

// ============================================================================
// Range Tests
// ============================================================================

TEST(range_basic) {
    VjParallelRange const r = vj_range(0, 100);
    ASSERT_EQ(0, r.start);
    ASSERT_EQ(100, r.end);
    ASSERT_EQ(1, r.step);
}

TEST(range_with_step) {
    VjParallelRange const r = vj_range_step(0, 100, 10);
    ASSERT_EQ(0, r.start);
    ASSERT_EQ(100, r.end);
    ASSERT_EQ(10, r.step);
}

TEST(range_split) {
    VjParallelRange const r = vj_range(0, 100);
    VjParallelRange chunks[4];

    size_t const n = vj_range_split(r, 4, chunks);
    ASSERT_EQ(4, n);
    
    // Verify chunks cover entire range
    ASSERT_EQ(0, chunks[0].start);
    ASSERT_EQ(100, chunks[3].end);
}

// ============================================================================
// Numeric Operations Tests
// ============================================================================

TEST(parallel_sum_i64) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[100];
    for (int i = 0; i < 100; i++) {
        data[i] = i + 1;
    }

    int64_t const sum = vj_parallel_sum_i64(ctx, data, 100);
    ASSERT_EQ(5050, sum);  // Sum of 1..100
    
    vj_parallel_destroy(ctx);
}

TEST(parallel_sum_f64) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    double data[10];
    for (int i = 0; i < 10; i++) {
        data[i] = (double)(i + 1);
    }

    double const sum = vj_parallel_sum_f64(ctx, data, 10);
    ASSERT_DOUBLE_EQ(55.0, sum, 1e-10);  // 1+2+...+10 = 55
    
    vj_parallel_destroy(ctx);
}

TEST(parallel_min_max_i64) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[] = {5, 3, 9, 1, 7, 2, 8};
    
    ASSERT_EQ(1, vj_parallel_min_i64(ctx, data, 7));
    ASSERT_EQ(9, vj_parallel_max_i64(ctx, data, 7));
    
    vj_parallel_destroy(ctx);
}

TEST(parallel_dot_product) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    double a[] = {1.0, 2.0, 3.0};
    double b[] = {4.0, 5.0, 6.0};

    double const dot = vj_parallel_dot_product(ctx, a, b, 3);
    ASSERT_DOUBLE_EQ(32.0, dot, 1e-10);  // 1*4 + 2*5 + 3*6 = 32
    
    vj_parallel_destroy(ctx);
}

// ============================================================================
// Pipeline Tests
// ============================================================================

[[maybe_unused]] static void add_one(void* input, void* output, void* user_data) {
    (void)user_data;
    *(int64_t*)output = *(int64_t*)input + 1;
}

TEST(pipeline_map_only) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    VjPipeline* pipeline = vj_pipeline_create();
    ASSERT_NOT_NULL(pipeline);
    
    ASSERT(vj_pipeline_add_map(pipeline, double_value, sizeof(int64_t), nullptr));
    
    int64_t data[] = {1, 2, 3, 4, 5};
    VjParallelArray* input = vj_parray_create(data, 5, sizeof(int64_t));
    
    VjParallelArray* result = vj_pipeline_execute(pipeline, ctx, input);
    ASSERT_NOT_NULL(result);
    ASSERT_EQ(5, vj_parray_count(result));

    int64_t const* res_data = static_cast<int64_t*>(vj_parray_data(result));
    for (int i = 0; i < 5; i++) {
        ASSERT_EQ(static_cast<int64_t>(i + 1) * 2, res_data[i]);
    }
    
    vj_parray_destroy(input);
    vj_parray_destroy(result);
    vj_pipeline_destroy(pipeline);
    vj_parallel_destroy(ctx);
}

TEST(pipeline_map_filter) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    VjPipeline* pipeline = vj_pipeline_create();
    ASSERT(vj_pipeline_add_map(pipeline, double_value, sizeof(int64_t), nullptr));
    ASSERT(vj_pipeline_add_filter(pipeline, is_even, nullptr));
    
    int64_t data[] = {1, 2, 3, 4, 5};
    VjParallelArray* input = vj_parray_create(data, 5, sizeof(int64_t));
    
    VjParallelArray* result = vj_pipeline_execute(pipeline, ctx, input);
    ASSERT_NOT_NULL(result);
    
    // After doubling: 2,4,6,8,10 - all even, so all kept
    ASSERT_EQ(5, vj_parray_count(result));
    
    vj_parray_destroy(input);
    vj_parray_destroy(result);
    vj_pipeline_destroy(pipeline);
    vj_parallel_destroy(ctx);
}

// ============================================================================
// Parallel Copy Tests
// ============================================================================

TEST(parallel_copy) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t src[100];
    int64_t dst[100];
    
    for (int i = 0; i < 100; i++) {
        src[i] = static_cast<int64_t>(i) * 10;
    }
    
    ASSERT(vj_parallel_copy(ctx, dst, src, 100, sizeof(int64_t)));
    
    for (int i = 0; i < 100; i++) {
        ASSERT_EQ(static_cast<int64_t>(i) * 10, dst[i]);
    }
    
    vj_parallel_destroy(ctx);
}

TEST(parallel_clone) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[] = {1, 2, 3, 4, 5};
    VjParallelArray* arr = vj_parray_create(data, 5, sizeof(int64_t));
    
    VjParallelArray* clone = vj_parallel_clone(ctx, arr);
    ASSERT_NOT_NULL(clone);
    ASSERT_EQ(5, vj_parray_count(clone));
    ASSERT(vj_parray_data(clone) != vj_parray_data(arr));  // Different memory

    int64_t const* clone_data = static_cast<int64_t*>(vj_parray_data(clone));
    for (int i = 0; i < 5; i++) {
        ASSERT_EQ(i + 1, clone_data[i]);
    }
    
    vj_parray_destroy(arr);
    vj_parray_destroy(clone);
    vj_parallel_destroy(ctx);
}

// ============================================================================
// Scan Tests
// ============================================================================

static void add_scan(const void* left, const void* right, void* result, void* user_data) {
    (void)user_data;
    *(int64_t*)result = *(const int64_t*)left + *(const int64_t*)right;
}

TEST(parallel_scan_inclusive) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[] = {1, 2, 3, 4, 5};
    VjParallelArray* input = vj_parray_create(data, 5, sizeof(int64_t));
    VjParallelArray* output = vj_parray_alloc(5, sizeof(int64_t));
    
    ASSERT(vj_parallel_scan_inclusive(ctx, input, output, add_scan, nullptr));

    int64_t const* result = static_cast<int64_t*>(vj_parray_data(output));
    ASSERT_EQ(1, result[0]);   // 1
    ASSERT_EQ(3, result[1]);   // 1+2
    ASSERT_EQ(6, result[2]);   // 1+2+3
    ASSERT_EQ(10, result[3]);  // 1+2+3+4
    ASSERT_EQ(15, result[4]);  // 1+2+3+4+5
    
    vj_parray_destroy(input);
    vj_parray_destroy(output);
    vj_parallel_destroy(ctx);
}

TEST(parallel_scan_exclusive) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[] = {1, 2, 3, 4, 5};
    VjParallelArray* input = vj_parray_create(data, 5, sizeof(int64_t));
    VjParallelArray* output = vj_parray_alloc(5, sizeof(int64_t));
    
    int64_t initial = 0;
    ASSERT(vj_parallel_scan_exclusive(ctx, input, output, &initial, add_scan, nullptr));

    int64_t const* result = static_cast<int64_t*>(vj_parray_data(output));
    ASSERT_EQ(0, result[0]);   // initial
    ASSERT_EQ(1, result[1]);   // 0+1
    ASSERT_EQ(3, result[2]);   // 0+1+2
    ASSERT_EQ(6, result[3]);   // 0+1+2+3
    ASSERT_EQ(10, result[4]);  // 0+1+2+3+4
    
    vj_parray_destroy(input);
    vj_parray_destroy(output);
    vj_parallel_destroy(ctx);
}

// ============================================================================
// Main
// ============================================================================

int main(void) {
    printf("=== Parallel Collections Tests ===\n\n");
    
    // Configuration
    RUN_TEST(default_config);
    RUN_TEST(context_create_destroy);
    RUN_TEST(global_context);
    
    // Array
    RUN_TEST(parray_create);
    RUN_TEST(parray_typed_view_and_guard);
    RUN_TEST(parray_wrap);
    RUN_TEST(parray_alloc);
    RUN_TEST(parray_get);
    
    // Map
    RUN_TEST(parallel_map);
    RUN_TEST(parallel_map_inplace);
    RUN_TEST(parallel_map_large);
    
    // Filter
    RUN_TEST(parallel_filter);
    RUN_TEST(parallel_filter_with_userdata);
    RUN_TEST(parallel_count_if);
    
    // Reduce
    RUN_TEST(parallel_reduce_sum);
    RUN_TEST(parallel_reduce_max);
    
    // ForEach
    RUN_TEST(parallel_foreach);
    RUN_TEST(parallel_for);
    
    // Sort
    RUN_TEST(parallel_sort);
    RUN_TEST(parallel_is_sorted);
    
    // Search
    RUN_TEST(parallel_find_if);
    RUN_TEST(parallel_any_of);
    RUN_TEST(parallel_all_of);
    RUN_TEST(parallel_none_of);
    
    // Generate
    RUN_TEST(parallel_generate);
    RUN_TEST(parallel_fill);
    RUN_TEST(parallel_iota);
    
    // Range
    RUN_TEST(range_basic);
    RUN_TEST(range_with_step);
    RUN_TEST(range_split);
    
    // Numeric
    RUN_TEST(parallel_sum_i64);
    RUN_TEST(parallel_sum_f64);
    RUN_TEST(parallel_min_max_i64);
    RUN_TEST(parallel_dot_product);
    
    // Pipeline
    RUN_TEST(pipeline_map_only);
    RUN_TEST(pipeline_map_filter);
    
    // Copy
    RUN_TEST(parallel_copy);
    RUN_TEST(parallel_clone);
    
    // Scan
    RUN_TEST(parallel_scan_inclusive);
    RUN_TEST(parallel_scan_exclusive);
    
    printf("\n=== Results: %d/%d tests passed ===\n", tests_passed, tests_run);
    return tests_run - tests_passed;
}

// NOLINTEND(readability-function-size)
// NOLINTEND(concurrency-mt-unsafe)

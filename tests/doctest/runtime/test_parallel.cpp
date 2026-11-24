/**
 * @file test_parallel.cpp
 * @brief Tests for parallel collections and algorithms
 */

// The standalone parallel runner uses process-exit assertions while checking
// deliberately concurrent native operations.
// NOLINTBEGIN(concurrency-mt-unsafe)
// NOLINTBEGIN(readability-function-size)

#include "doctest/doctest.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <cmath>

#include "vj/parallel.hpp"
#include "vj/parallel_view.hpp"
#include "vj/atomics.hpp"


// ============================================================================
// ============================================================================
// Configuration Tests
// ============================================================================

static void test_default_config(void) {
    VjParallelConfig const config = vj_parallel_default_config();
    REQUIRE(((0) == (config.num_threads)));  // Auto-detect
    REQUIRE((config.min_chunk_size > 0));
    REQUIRE((config.max_chunk_size >= config.min_chunk_size));
    REQUIRE((config.work_stealing));
}

static void test_context_create_destroy(void) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    REQUIRE((ctx) != nullptr);
    vj_parallel_destroy(ctx);
}

static void test_global_context(void) {
    VjParallelContext const* ctx1 = vj_parallel_global();
    REQUIRE((ctx1) != nullptr);

    VjParallelContext const* ctx2 = vj_parallel_global();
    REQUIRE(((ctx1) == (ctx2)));  // Same instance
}

// ============================================================================
// Array Tests
// ============================================================================

static void test_parray_create(void) {
    int64_t data[] = {1, 2, 3, 4, 5};
    VjParallelArray* arr = vj_parray_create(data, 5, sizeof(int64_t));
    REQUIRE((arr) != nullptr);
    REQUIRE(((5) == (vj_parray_count(arr))));
    
    // Verify data was copied
    int64_t const* arr_data = static_cast<int64_t*>(vj_parray_data(arr));
    for (int i = 0; i < 5; i++) {
        REQUIRE(((i + 1) == (arr_data[i])));
    }
    
    vj_parray_destroy(arr);
}

static void test_parray_typed_view_and_guard(void) {
    int64_t data[] = {1, 2, 3, 4, 5};
    vj::ParallelArrayGuard guard(vj_parray_create(data, 5, sizeof(int64_t)));
    REQUIRE((guard));

    const vj::ParallelArrayView view = guard.view();
    REQUIRE((view));
    REQUIRE(((5) == (view.count())));
    REQUIRE(((sizeof(int64_t)) == (view.element_size())));
    REQUIRE(((5 * sizeof(int64_t)) == (view.byte_size())));
    REQUIRE((view.owns_data()));
    REQUIRE(((5) == (view.bytes().size() / sizeof(int64_t))));
    const std::span<const int64_t> values = view.values<int64_t>();
    REQUIRE(((5) == (values.size())));
    REQUIRE(((1) == (values[0])));
    REQUIRE(((5) == (values[4])));
    REQUIRE((view.values<float>().empty()));

    vj::ParallelArrayGuard moved(std::move(guard));
    REQUIRE((!guard));
    REQUIRE((moved));
}

static void test_parray_wrap(void) {
    int64_t data[] = {10, 20, 30};
    VjParallelArray* arr = vj_parray_wrap(data, 3, sizeof(int64_t));
    REQUIRE((arr) != nullptr);
    REQUIRE(((3) == (vj_parray_count(arr))));
    REQUIRE(((data) == (vj_parray_data(arr))));  // Same pointer
    
    vj_parray_destroy(arr);  // Should not free data
    
    // Verify data still accessible
    REQUIRE(((10) == (data[0])));
}

static void test_parray_alloc(void) {
    VjParallelArray* arr = vj_parray_alloc(100, sizeof(double));
    REQUIRE((arr) != nullptr);
    REQUIRE(((100) == (vj_parray_count(arr))));
    
    // Should be zeroed
    double const* data = static_cast<double*>(vj_parray_data(arr));
    for (int i = 0; i < 100; i++) {
        REQUIRE((std::fabs((0.0) - (data[i])) <= (1e-10)));
    }
    
    vj_parray_destroy(arr);
}

static void test_parray_get(void) {
    int64_t data[] = {100, 200, 300, 400};
    VjParallelArray* arr = vj_parray_create(data, 4, sizeof(int64_t));

    int64_t const* elem0 = static_cast<int64_t*>(vj_parray_get(arr, 0));
    int64_t const* elem2 = static_cast<int64_t*>(vj_parray_get(arr, 2));

    REQUIRE(((100) == (*elem0)));
    REQUIRE(((300) == (*elem2)));
    
    // Out of bounds
    REQUIRE((vj_parray_get(arr, 10)) == nullptr);
    
    vj_parray_destroy(arr);
}

// ============================================================================
// Parallel Map Tests
// ============================================================================

static void double_value(void* input, void* output, void* user_data) {
    (void)user_data;
    *(int64_t*)output = *(int64_t*)input * 2;
}

static void test_parallel_map(void) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    VjParallelArray* input = vj_parray_create(data, 10, sizeof(int64_t));
    VjParallelArray* output = vj_parray_alloc(10, sizeof(int64_t));
    
    REQUIRE((vj_parallel_map(ctx, input, output, double_value, nullptr)));

    int64_t const* result = static_cast<int64_t*>(vj_parray_data(output));
    for (int i = 0; i < 10; i++) {
        REQUIRE(((static_cast<int64_t>(i + 1) * 2) == (result[i])));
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

static void test_parallel_map_inplace(void) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[] = {1, 2, 3, 4, 5};
    VjParallelArray* arr = vj_parray_create(data, 5, sizeof(int64_t));
    
    REQUIRE((vj_parallel_map_inplace(ctx, arr, square_value, nullptr)));

    int64_t const* result = static_cast<int64_t*>(vj_parray_data(arr));
    int64_t const expected[] = {1, 4, 9, 16, 25};
    for (int i = 0; i < 5; i++) {
        REQUIRE(((expected[i]) == (result[i])));
    }
    
    vj_parray_destroy(arr);
    vj_parallel_destroy(ctx);
}

static void test_parallel_map_large(void) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());

    size_t const n = 10000;
    VjParallelArray* input = vj_parray_alloc(n, sizeof(int64_t));
    VjParallelArray* output = vj_parray_alloc(n, sizeof(int64_t));
    
    // Fill with 1..n
    int64_t* data = static_cast<int64_t*>(vj_parray_data(input));
    for (size_t i = 0; i < n; i++) {
        data[i] = static_cast<int64_t>(i) + 1;
    }
    
    REQUIRE((vj_parallel_map(ctx, input, output, double_value, nullptr)));

    int64_t const* result = static_cast<int64_t*>(vj_parray_data(output));
    for (size_t i = 0; i < n; i++) {
        REQUIRE((((int64_t)(i + 1) * 2) == (result[i])));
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

static void test_parallel_filter(void) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    VjParallelArray* input = vj_parray_create(data, 10, sizeof(int64_t));
    
    VjParallelArray* filtered = vj_parallel_filter(ctx, input, is_even, nullptr);
    REQUIRE((filtered) != nullptr);
    REQUIRE(((5) == (vj_parray_count(filtered))));

    int64_t const* result = static_cast<int64_t*>(vj_parray_data(filtered));
    REQUIRE(((2) == (result[0])));
    REQUIRE(((4) == (result[1])));
    REQUIRE(((6) == (result[2])));
    REQUIRE(((8) == (result[3])));
    REQUIRE(((10) == (result[4])));
    
    vj_parray_destroy(input);
    vj_parray_destroy(filtered);
    vj_parallel_destroy(ctx);
}

static bool greater_than(const void* element, void* user_data) {
    int64_t const threshold = *(int64_t*)user_data;
    return *(const int64_t*)element > threshold;
}

static void test_parallel_filter_with_userdata(void) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[] = {1, 5, 10, 15, 20, 25, 30};
    VjParallelArray* input = vj_parray_create(data, 7, sizeof(int64_t));
    
    int64_t threshold = 12;
    VjParallelArray* filtered = vj_parallel_filter(ctx, input, greater_than, &threshold);
    REQUIRE((filtered) != nullptr);
    REQUIRE(((4) == (vj_parray_count(filtered))));

    int64_t const* result = static_cast<int64_t*>(vj_parray_data(filtered));
    REQUIRE(((15) == (result[0])));
    REQUIRE(((20) == (result[1])));
    REQUIRE(((25) == (result[2])));
    REQUIRE(((30) == (result[3])));
    
    vj_parray_destroy(input);
    vj_parray_destroy(filtered);
    vj_parallel_destroy(ctx);
}

static void test_parallel_count_if(void) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    VjParallelArray* arr = vj_parray_create(data, 10, sizeof(int64_t));

    size_t const count = vj_parallel_count_if(ctx, arr, is_even, nullptr);
    REQUIRE(((5) == (count)));
    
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

static void test_parallel_reduce_sum(void) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[] = {1, 2, 3, 4, 5};
    VjParallelArray* arr = vj_parray_create(data, 5, sizeof(int64_t));
    
    int64_t initial = 0;
    int64_t result;
    
    REQUIRE((vj_parallel_reduce(ctx, arr, &initial, &result, sum_reduce, nullptr)));
    REQUIRE(((15) == (result)));  // 1+2+3+4+5 = 15
    
    vj_parray_destroy(arr);
    vj_parallel_destroy(ctx);
}

static void max_reduce(const void* left, const void* right, void* result, void* user_data) {
    (void)user_data;
    int64_t const l = *(const int64_t*)left;
    int64_t const r = *(const int64_t*)right;
    *(int64_t*)result = l > r ? l : r;
}

static void test_parallel_reduce_max(void) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[] = {5, 3, 9, 1, 7, 2};
    VjParallelArray* arr = vj_parray_create(data, 6, sizeof(int64_t));
    
    int64_t initial = INT64_MIN;
    int64_t result;
    
    REQUIRE((vj_parallel_reduce(ctx, arr, &initial, &result, max_reduce, nullptr)));
    REQUIRE(((9) == (result)));
    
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

static void test_parallel_foreach(void) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    vj_atomic_int64_init(&foreach_sum, 0);
    
    int64_t data[] = {10, 20, 30, 40, 50};
    VjParallelArray* arr = vj_parray_create(data, 5, sizeof(int64_t));
    
    REQUIRE((vj_parallel_foreach(ctx, arr, accumulate, nullptr)));
    REQUIRE(((150) == (vj_atomic_int64_load(&foreach_sum, VJ_MO_RELAXED))));
    
    vj_parray_destroy(arr);
    vj_parallel_destroy(ctx);
}

static VjAtomicInt64 for_counter;

static void increment_counter(size_t index, void* user_data) {
    (void)index;
    (void)user_data;
    vj_atomic_int64_fetch_add(&for_counter, 1, VJ_MO_RELAXED);
}

static void test_parallel_for(void) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    vj_atomic_int64_init(&for_counter, 0);
    
    REQUIRE((vj_parallel_for(ctx, 0, 1000, increment_counter, nullptr)));
    REQUIRE(((1000) == (vj_atomic_int64_load(&for_counter, VJ_MO_RELAXED))));
    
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

static void test_parallel_sort(void) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[] = {5, 2, 8, 1, 9, 3, 7, 4, 6, 0};
    VjParallelArray* arr = vj_parray_create(data, 10, sizeof(int64_t));
    
    REQUIRE((vj_parallel_sort(ctx, arr, compare_int64, nullptr)));

    int64_t const* result = static_cast<int64_t*>(vj_parray_data(arr));
    for (int i = 0; i < 10; i++) {
        REQUIRE(((i) == (result[i])));
    }
    
    vj_parray_destroy(arr);
    vj_parallel_destroy(ctx);
}

static void test_parallel_is_sorted(void) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t sorted[] = {1, 2, 3, 4, 5};
    int64_t unsorted[] = {1, 3, 2, 4, 5};
    
    VjParallelArray* arr1 = vj_parray_create(sorted, 5, sizeof(int64_t));
    VjParallelArray* arr2 = vj_parray_create(unsorted, 5, sizeof(int64_t));
    
    REQUIRE((vj_parallel_is_sorted(ctx, arr1, compare_int64, nullptr)));
    REQUIRE((!vj_parallel_is_sorted(ctx, arr2, compare_int64, nullptr)));
    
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

static void test_parallel_find_if(void) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[] = {10, 20, 30, 40, 50};
    VjParallelArray* arr = vj_parray_create(data, 5, sizeof(int64_t));
    
    int64_t target = 30;
    size_t idx = vj_parallel_find_if(ctx, arr, equals_target, &target);
    REQUIRE(((2) == (idx)));
    
    target = 100;
    idx = vj_parallel_find_if(ctx, arr, equals_target, &target);
    REQUIRE(((SIZE_MAX) == (idx)));
    
    vj_parray_destroy(arr);
    vj_parallel_destroy(ctx);
}

static void test_parallel_any_of(void) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[] = {1, 3, 5, 7, 9};  // All odd
    VjParallelArray* arr = vj_parray_create(data, 5, sizeof(int64_t));
    
    REQUIRE((!vj_parallel_any_of(ctx, arr, is_even, nullptr)));
    
    int64_t data2[] = {1, 2, 3, 5, 7};  // Has one even
    VjParallelArray* arr2 = vj_parray_create(data2, 5, sizeof(int64_t));
    
    REQUIRE((vj_parallel_any_of(ctx, arr2, is_even, nullptr)));
    
    vj_parray_destroy(arr);
    vj_parray_destroy(arr2);
    vj_parallel_destroy(ctx);
}

static void test_parallel_all_of(void) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[] = {2, 4, 6, 8, 10};  // All even
    VjParallelArray* arr = vj_parray_create(data, 5, sizeof(int64_t));
    
    REQUIRE((vj_parallel_all_of(ctx, arr, is_even, nullptr)));
    
    int64_t data2[] = {2, 4, 5, 8, 10};  // One odd
    VjParallelArray* arr2 = vj_parray_create(data2, 5, sizeof(int64_t));
    
    REQUIRE((!vj_parallel_all_of(ctx, arr2, is_even, nullptr)));
    
    vj_parray_destroy(arr);
    vj_parray_destroy(arr2);
    vj_parallel_destroy(ctx);
}

static void test_parallel_none_of(void) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[] = {1, 3, 5, 7, 9};  // All odd
    VjParallelArray* arr = vj_parray_create(data, 5, sizeof(int64_t));
    
    REQUIRE((vj_parallel_none_of(ctx, arr, is_even, nullptr)));
    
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

static void test_parallel_generate(void) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    VjParallelArray* arr = vj_parray_alloc(10, sizeof(int64_t));
    
    REQUIRE((vj_parallel_generate(ctx, arr, generate_square, nullptr)));

    int64_t const* data = static_cast<int64_t*>(vj_parray_data(arr));
    for (size_t i = 0; i < 10; i++) {
        REQUIRE((((int64_t)(i * i)) == (data[i])));
    }
    
    vj_parray_destroy(arr);
    vj_parallel_destroy(ctx);
}

static void test_parallel_fill(void) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    VjParallelArray* arr = vj_parray_alloc(100, sizeof(int64_t));
    int64_t value = 42;
    
    REQUIRE((vj_parallel_fill(ctx, arr, &value)));

    int64_t const* data = static_cast<int64_t*>(vj_parray_data(arr));
    for (size_t i = 0; i < 100; i++) {
        REQUIRE(((42) == (data[i])));
    }
    
    vj_parray_destroy(arr);
    vj_parallel_destroy(ctx);
}

static void test_parallel_iota(void) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    VjParallelArray* arr = vj_parray_alloc(10, sizeof(int64_t));
    
    REQUIRE((vj_parallel_iota(ctx, arr, 100)));

    int64_t const* data = static_cast<int64_t*>(vj_parray_data(arr));
    for (size_t i = 0; i < 10; i++) {
        REQUIRE(((100 + (int64_t)i) == (data[i])));
    }
    
    vj_parray_destroy(arr);
    vj_parallel_destroy(ctx);
}

// ============================================================================
// Range Tests
// ============================================================================

static void test_range_basic(void) {
    VjParallelRange const r = vj_range(0, 100);
    REQUIRE(((0) == (r.start)));
    REQUIRE(((100) == (r.end)));
    REQUIRE(((1) == (r.step)));
}

static void test_range_with_step(void) {
    VjParallelRange const r = vj_range_step(0, 100, 10);
    REQUIRE(((0) == (r.start)));
    REQUIRE(((100) == (r.end)));
    REQUIRE(((10) == (r.step)));
}

static void test_range_split(void) {
    VjParallelRange const r = vj_range(0, 100);
    VjParallelRange chunks[4];

    size_t const n = vj_range_split(r, 4, chunks);
    REQUIRE(((4) == (n)));
    
    // Verify chunks cover entire range
    REQUIRE(((0) == (chunks[0].start)));
    REQUIRE(((100) == (chunks[3].end)));
}

// ============================================================================
// Numeric Operations Tests
// ============================================================================

static void test_parallel_sum_i64(void) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[100];
    for (int i = 0; i < 100; i++) {
        data[i] = i + 1;
    }

    int64_t const sum = vj_parallel_sum_i64(ctx, data, 100);
    REQUIRE(((5050) == (sum)));  // Sum of 1..100
    
    vj_parallel_destroy(ctx);
}

static void test_parallel_sum_f64(void) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    double data[10];
    for (int i = 0; i < 10; i++) {
        data[i] = (double)(i + 1);
    }

    double const sum = vj_parallel_sum_f64(ctx, data, 10);
    REQUIRE((std::fabs((55.0) - (sum)) <= (1e-10)));  // 1+2+...+10 = 55
    
    vj_parallel_destroy(ctx);
}

static void test_parallel_min_max_i64(void) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[] = {5, 3, 9, 1, 7, 2, 8};
    
    REQUIRE(((1) == (vj_parallel_min_i64(ctx, data, 7))));
    REQUIRE(((9) == (vj_parallel_max_i64(ctx, data, 7))));
    
    vj_parallel_destroy(ctx);
}

static void test_parallel_dot_product(void) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    double a[] = {1.0, 2.0, 3.0};
    double b[] = {4.0, 5.0, 6.0};

    double const dot = vj_parallel_dot_product(ctx, a, b, 3);
    REQUIRE((std::fabs((32.0) - (dot)) <= (1e-10)));  // 1*4 + 2*5 + 3*6 = 32
    
    vj_parallel_destroy(ctx);
}

// ============================================================================
// Pipeline Tests
// ============================================================================

[[maybe_unused]] static void add_one(void* input, void* output, void* user_data) {
    (void)user_data;
    *(int64_t*)output = *(int64_t*)input + 1;
}

static void test_pipeline_map_only(void) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    VjPipeline* pipeline = vj_pipeline_create();
    REQUIRE((pipeline) != nullptr);
    
    REQUIRE((vj_pipeline_add_map(pipeline, double_value, sizeof(int64_t), nullptr)));
    
    int64_t data[] = {1, 2, 3, 4, 5};
    VjParallelArray* input = vj_parray_create(data, 5, sizeof(int64_t));
    
    VjParallelArray* result = vj_pipeline_execute(pipeline, ctx, input);
    REQUIRE((result) != nullptr);
    REQUIRE(((5) == (vj_parray_count(result))));

    int64_t const* res_data = static_cast<int64_t*>(vj_parray_data(result));
    for (int i = 0; i < 5; i++) {
        REQUIRE(((static_cast<int64_t>(i + 1) * 2) == (res_data[i])));
    }
    
    vj_parray_destroy(input);
    vj_parray_destroy(result);
    vj_pipeline_destroy(pipeline);
    vj_parallel_destroy(ctx);
}

static void test_pipeline_map_filter(void) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    VjPipeline* pipeline = vj_pipeline_create();
    REQUIRE((vj_pipeline_add_map(pipeline, double_value, sizeof(int64_t), nullptr)));
    REQUIRE((vj_pipeline_add_filter(pipeline, is_even, nullptr)));
    
    int64_t data[] = {1, 2, 3, 4, 5};
    VjParallelArray* input = vj_parray_create(data, 5, sizeof(int64_t));
    
    VjParallelArray* result = vj_pipeline_execute(pipeline, ctx, input);
    REQUIRE((result) != nullptr);
    
    // After doubling: 2,4,6,8,10 - all even, so all kept
    REQUIRE(((5) == (vj_parray_count(result))));
    
    vj_parray_destroy(input);
    vj_parray_destroy(result);
    vj_pipeline_destroy(pipeline);
    vj_parallel_destroy(ctx);
}

// ============================================================================
// Parallel Copy Tests
// ============================================================================

static void test_parallel_copy(void) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t src[100];
    int64_t dst[100];
    
    for (int i = 0; i < 100; i++) {
        src[i] = static_cast<int64_t>(i) * 10;
    }
    
    REQUIRE((vj_parallel_copy(ctx, dst, src, 100, sizeof(int64_t))));
    
    for (int i = 0; i < 100; i++) {
        REQUIRE(((static_cast<int64_t>(i) * 10) == (dst[i])));
    }
    
    vj_parallel_destroy(ctx);
}

static void test_parallel_clone(void) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[] = {1, 2, 3, 4, 5};
    VjParallelArray* arr = vj_parray_create(data, 5, sizeof(int64_t));
    
    VjParallelArray* clone = vj_parallel_clone(ctx, arr);
    REQUIRE((clone) != nullptr);
    REQUIRE(((5) == (vj_parray_count(clone))));
    REQUIRE((vj_parray_data(clone) != vj_parray_data(arr)));  // Different memory

    int64_t const* clone_data = static_cast<int64_t*>(vj_parray_data(clone));
    for (int i = 0; i < 5; i++) {
        REQUIRE(((i + 1) == (clone_data[i])));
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

static void test_parallel_scan_inclusive(void) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[] = {1, 2, 3, 4, 5};
    VjParallelArray* input = vj_parray_create(data, 5, sizeof(int64_t));
    VjParallelArray* output = vj_parray_alloc(5, sizeof(int64_t));
    
    REQUIRE((vj_parallel_scan_inclusive(ctx, input, output, add_scan, nullptr)));

    int64_t const* result = static_cast<int64_t*>(vj_parray_data(output));
    REQUIRE(((1) == (result[0])));   // 1
    REQUIRE(((3) == (result[1])));   // 1+2
    REQUIRE(((6) == (result[2])));   // 1+2+3
    REQUIRE(((10) == (result[3])));  // 1+2+3+4
    REQUIRE(((15) == (result[4])));  // 1+2+3+4+5
    
    vj_parray_destroy(input);
    vj_parray_destroy(output);
    vj_parallel_destroy(ctx);
}

static void test_parallel_scan_exclusive(void) {
    VjParallelContext* ctx = vj_parallel_create(vj_parallel_default_config());
    
    int64_t data[] = {1, 2, 3, 4, 5};
    VjParallelArray* input = vj_parray_create(data, 5, sizeof(int64_t));
    VjParallelArray* output = vj_parray_alloc(5, sizeof(int64_t));
    
    int64_t initial = 0;
    REQUIRE((vj_parallel_scan_exclusive(ctx, input, output, &initial, add_scan, nullptr)));

    int64_t const* result = static_cast<int64_t*>(vj_parray_data(output));
    REQUIRE(((0) == (result[0])));   // initial
    REQUIRE(((1) == (result[1])));   // 0+1
    REQUIRE(((3) == (result[2])));   // 0+1+2
    REQUIRE(((6) == (result[3])));   // 0+1+2+3
    REQUIRE(((10) == (result[4])));  // 0+1+2+3+4
    
    vj_parray_destroy(input);
    vj_parray_destroy(output);
    vj_parallel_destroy(ctx);
}

// ============================================================================

TEST_CASE("default config") {
    test_default_config();
}

TEST_CASE("context create destroy") {
    test_context_create_destroy();
}

TEST_CASE("global context") {
    test_global_context();
}

TEST_CASE("parray create") {
    test_parray_create();
}

TEST_CASE("parray typed view and guard") {
    test_parray_typed_view_and_guard();
}

TEST_CASE("parray wrap") {
    test_parray_wrap();
}

TEST_CASE("parray alloc") {
    test_parray_alloc();
}

TEST_CASE("parray get") {
    test_parray_get();
}

TEST_CASE("parallel map") {
    test_parallel_map();
}

TEST_CASE("parallel map inplace") {
    test_parallel_map_inplace();
}

TEST_CASE("parallel map large") {
    test_parallel_map_large();
}

TEST_CASE("parallel filter") {
    test_parallel_filter();
}

TEST_CASE("parallel filter with userdata") {
    test_parallel_filter_with_userdata();
}

TEST_CASE("parallel count if") {
    test_parallel_count_if();
}

TEST_CASE("parallel reduce sum") {
    test_parallel_reduce_sum();
}

TEST_CASE("parallel reduce max") {
    test_parallel_reduce_max();
}

TEST_CASE("parallel foreach") {
    test_parallel_foreach();
}

TEST_CASE("parallel for") {
    test_parallel_for();
}

TEST_CASE("parallel sort") {
    test_parallel_sort();
}

TEST_CASE("parallel is sorted") {
    test_parallel_is_sorted();
}

TEST_CASE("parallel find if") {
    test_parallel_find_if();
}

TEST_CASE("parallel any of") {
    test_parallel_any_of();
}

TEST_CASE("parallel all of") {
    test_parallel_all_of();
}

TEST_CASE("parallel none of") {
    test_parallel_none_of();
}

TEST_CASE("parallel generate") {
    test_parallel_generate();
}

TEST_CASE("parallel fill") {
    test_parallel_fill();
}

TEST_CASE("parallel iota") {
    test_parallel_iota();
}

TEST_CASE("range basic") {
    test_range_basic();
}

TEST_CASE("range with step") {
    test_range_with_step();
}

TEST_CASE("range split") {
    test_range_split();
}

TEST_CASE("parallel sum i64") {
    test_parallel_sum_i64();
}

TEST_CASE("parallel sum f64") {
    test_parallel_sum_f64();
}

TEST_CASE("parallel min max i64") {
    test_parallel_min_max_i64();
}

TEST_CASE("parallel dot product") {
    test_parallel_dot_product();
}

TEST_CASE("pipeline map only") {
    test_pipeline_map_only();
}

TEST_CASE("pipeline map filter") {
    test_pipeline_map_filter();
}

TEST_CASE("parallel copy") {
    test_parallel_copy();
}

TEST_CASE("parallel clone") {
    test_parallel_clone();
}

TEST_CASE("parallel scan inclusive") {
    test_parallel_scan_inclusive();
}

TEST_CASE("parallel scan exclusive") {
    test_parallel_scan_exclusive();
}


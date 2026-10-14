/**
 * @file test_lazy_init.cpp
 * @brief Tests for lazy initialization module
 */

#include <atomic>
#include <cstdint>
#include "vj/lazy_init.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>


// ============================================================================
// Test Framework
// ============================================================================

static int tests_run = 0;
static int tests_passed = 0;

#define TEST_BEGIN() do { tests_run = 0; tests_passed = 0; } while(0)
#define TEST_END() do { \
    printf("\n%d/%d tests passed\n", tests_passed, tests_run); \
    return tests_passed == tests_run ? 0 : 1; \
} while(0)

#define TEST_RUN(test) do { \
    printf("Running %s... ", #test); \
    tests_run++; \
    test(); \
    tests_passed++; \
    printf("PASSED\n"); \
} while(0)

#define TEST_ASSERT(cond) do { \
    if (!(cond)) { \
        printf("FAILED at %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::abort(); \
    } \
} while(0)

// ============================================================================
// Test Helpers
// ============================================================================

static int init_call_count = 0;

static void* test_init_fn(void* ctx) {
    init_call_count++;
    int* val = static_cast<int*>(malloc(sizeof(int)));
    if (val) *val = (int)(uintptr_t)ctx;
    return val;
}

static void* test_init_null(void* ctx) {
    (void)ctx;
    return nullptr;
}

static void* elem_init_fn(size_t index, void* ctx) {
    (void)ctx;
    int* val = static_cast<int*>(malloc(sizeof(int)));
    if (val) *val = (int)(index * 10);
    return val;
}

static int destroy_count = 0;

static void test_destroy(void* value) {
    destroy_count++;
    free(value);
}

// ============================================================================
// Once Cell Tests
// ============================================================================

static void test_once_cell_basic(void) {
    VjOnceCell cell = VJ_ONCE_CELL_INIT;
    
    TEST_ASSERT(!vj_once_is_ready(&cell));
    
    init_call_count = 0;
    int* val = static_cast<int*>(vj_once_get(&cell, test_init_fn, (void*)42));
    
    TEST_ASSERT(val != nullptr);
    TEST_ASSERT(*val == 42);
    TEST_ASSERT(init_call_count == 1);
    TEST_ASSERT(vj_once_is_ready(&cell));
    
    // Second call should return same value without calling init
    int const* val2 = static_cast<int*>(vj_once_get(&cell, test_init_fn, (void*)99));
    TEST_ASSERT(val2 == val);
    TEST_ASSERT(*val2 == 42);  // Original value
    TEST_ASSERT(init_call_count == 1);  // Not called again
    
    free(val);
}

static void test_once_get_if_ready(void) {
    VjOnceCell cell = VJ_ONCE_CELL_INIT;
    
    // Before init
    TEST_ASSERT(vj_once_get_if_ready(&cell) == nullptr);
    
    // After init
    int* val = static_cast<int*>(vj_once_get(&cell, test_init_fn, (void*)1));
    TEST_ASSERT(vj_once_get_if_ready(&cell) == val);
    
    free(val);
}

static void test_once_reset(void) {
    VjOnceCell cell = VJ_ONCE_CELL_INIT;
    
    int* val1 = static_cast<int*>(vj_once_get(&cell, test_init_fn, (void*)10));
    TEST_ASSERT(*val1 == 10);
    
    vj_once_reset(&cell);
    TEST_ASSERT(!vj_once_is_ready(&cell));
    free(val1);
    
    int* val2 = static_cast<int*>(vj_once_get(&cell, test_init_fn, (void*)20));
    TEST_ASSERT(*val2 == 20);
    
    free(val2);
}

static void test_once_null_init(void) {
    VjOnceCell cell = VJ_ONCE_CELL_INIT;

    void const* val = vj_once_get(&cell, test_init_null, nullptr);
    TEST_ASSERT(val == nullptr);
    TEST_ASSERT(atomic_load(&cell.state) == VJ_LAZY_ERROR);
}

// ============================================================================
// Lazy Pointer Tests
// ============================================================================

static void test_lazy_ptr_basic(void) {
    VjLazyPtr lazy = VJ_LAZY_PTR_INIT(100);
    
    TEST_ASSERT(!vj_lazy_ptr_is_allocated(&lazy));

    void const* ptr = vj_lazy_ptr_get(&lazy);
    TEST_ASSERT(ptr != nullptr);
    TEST_ASSERT(vj_lazy_ptr_is_allocated(&lazy));
    
    // Second call returns same pointer
    void const* ptr2 = vj_lazy_ptr_get(&lazy);
    TEST_ASSERT(ptr2 == ptr);
    
    vj_lazy_ptr_free(&lazy);
    TEST_ASSERT(!vj_lazy_ptr_is_allocated(&lazy));
}

static void test_lazy_ptr_if_ready(void) {
    VjLazyPtr lazy = VJ_LAZY_PTR_INIT(50);
    
    TEST_ASSERT(vj_lazy_ptr_get_if_ready(&lazy) == nullptr);

    void const* ptr = vj_lazy_ptr_get(&lazy);
    TEST_ASSERT(vj_lazy_ptr_get_if_ready(&lazy) == ptr);
    
    vj_lazy_ptr_free(&lazy);
}

// ============================================================================
// Lazy Value Tests
// ============================================================================

static void test_lazy_value_basic(void) {
    destroy_count = 0;
    
    VjLazyValue lazy{};
    vj_lazy_init(&lazy, test_init_fn, (void*)42, test_destroy);
    
    TEST_ASSERT(vj_lazy_get_if_ready(&lazy) == nullptr);

    int const* val = static_cast<int*>(vj_lazy_get(&lazy));
    TEST_ASSERT(val != nullptr);
    TEST_ASSERT(*val == 42);

    int const* val2 = static_cast<int*>(vj_lazy_get(&lazy));
    TEST_ASSERT(val2 == val);
    
    vj_lazy_destroy(&lazy);
    TEST_ASSERT(destroy_count == 1);
}

static void test_lazy_value_force(void) {
    destroy_count = 0;
    init_call_count = 0;
    
    VjLazyValue lazy{};
    vj_lazy_init(&lazy, test_init_fn, (void*)1, test_destroy);
    
    vj_lazy_get(&lazy);
    TEST_ASSERT(init_call_count == 1);
    
    // Force recompute
    lazy.context = (void*)2;  // Change context
    vj_lazy_force(&lazy);
    TEST_ASSERT(init_call_count == 2);
    TEST_ASSERT(destroy_count == 1);  // Old value destroyed
    
    vj_lazy_destroy(&lazy);
}

// ============================================================================
// Lazy Array Tests
// ============================================================================

static void test_lazy_array_basic(void) {
    VjLazyArray* array = vj_lazy_array_create(10, sizeof(int),
                                              elem_init_fn, nullptr, free);
    TEST_ASSERT(array != nullptr);
    TEST_ASSERT(array->capacity == 10);
    TEST_ASSERT(vj_lazy_array_count_ready(array) == 0);
    
    vj_lazy_array_destroy(array);
}

static void test_lazy_array_get(void) {
    VjLazyArray* array = vj_lazy_array_create(10, sizeof(int),
                                              elem_init_fn, nullptr, free);
    
    // Get element - should initialize
    int const* val = static_cast<int*>(vj_lazy_array_get(array, 3));
    TEST_ASSERT(val != nullptr);
    TEST_ASSERT(*val == 30);  // index * 10
    TEST_ASSERT(vj_lazy_array_is_ready(array, 3));
    TEST_ASSERT(vj_lazy_array_count_ready(array) == 1);
    
    // Get same element again
    int const* val2 = static_cast<int*>(vj_lazy_array_get(array, 3));
    TEST_ASSERT(val2 == val);
    
    // Get different element
    int const* val5 = static_cast<int*>(vj_lazy_array_get(array, 5));
    TEST_ASSERT(*val5 == 50);
    TEST_ASSERT(vj_lazy_array_count_ready(array) == 2);
    
    vj_lazy_array_destroy(array);
}

static void test_lazy_array_get_if_ready(void) {
    VjLazyArray* array = vj_lazy_array_create(10, sizeof(int),
                                              elem_init_fn, nullptr, free);
    
    // Not yet initialized
    TEST_ASSERT(vj_lazy_array_get_if_ready(array, 0) == nullptr);
    
    // Initialize
    vj_lazy_array_get(array, 0);
    
    // Now ready
    TEST_ASSERT(vj_lazy_array_get_if_ready(array, 0) != nullptr);
    
    vj_lazy_array_destroy(array);
}

static void test_lazy_array_prefetch(void) {
    VjLazyArray* array = vj_lazy_array_create(10, sizeof(int),
                                              elem_init_fn, nullptr, free);
    
    TEST_ASSERT(vj_lazy_array_count_ready(array) == 0);
    
    // Prefetch first 5 elements
    vj_lazy_array_prefetch(array, 0, 5);
    
    TEST_ASSERT(vj_lazy_array_count_ready(array) == 5);
    TEST_ASSERT(vj_lazy_array_is_ready(array, 0));
    TEST_ASSERT(vj_lazy_array_is_ready(array, 4));
    TEST_ASSERT(!vj_lazy_array_is_ready(array, 5));
    
    vj_lazy_array_destroy(array);
}

static void test_lazy_array_out_of_bounds(void) {
    VjLazyArray* array = vj_lazy_array_create(5, sizeof(int),
                                              elem_init_fn, nullptr, free);
    
    TEST_ASSERT(vj_lazy_array_get(array, 100) == nullptr);
    TEST_ASSERT(!vj_lazy_array_is_ready(array, 100));
    
    vj_lazy_array_destroy(array);
}

// ============================================================================
// Singleton Tests
// ============================================================================

static void test_singleton_basic(void) {
    // Clean up any previous state
    vj_singleton_destroy_all();
    
    static VjLazySingleton singleton = {};
    destroy_count = 0;
    init_call_count = 0;

    int const* instance =
        static_cast<int*>(vj_singleton_get(&singleton, test_init_fn, (void*)99, test_destroy));
    TEST_ASSERT(instance != nullptr);
    TEST_ASSERT(*instance == 99);
    TEST_ASSERT(init_call_count == 1);
    
    // Get again - same instance
    int const* instance2 =
        static_cast<int*>(vj_singleton_get(&singleton, test_init_fn, (void*)1, test_destroy));
    TEST_ASSERT(instance2 == instance);
    TEST_ASSERT(init_call_count == 1);  // Not called again
    
    vj_singleton_destroy_all();
    TEST_ASSERT(destroy_count == 1);
}

static void test_singleton_destroy(void) {
    static VjLazySingleton singleton = {};
    destroy_count = 0;
    
    vj_singleton_get(&singleton, test_init_fn, (void*)1, test_destroy);
    
    vj_singleton_destroy(&singleton);
    TEST_ASSERT(destroy_count == 1);
}

// ============================================================================
// Deferred Queue Tests
// ============================================================================

static int deferred_sum = 0;

static void* deferred_add_fn(void* ctx) {
    deferred_sum += (int)(uintptr_t)ctx;
    return nullptr;
}

static void test_deferred_basic(void) {
    VjDeferredQueue* queue = vj_deferred_create();
    TEST_ASSERT(queue != nullptr);
    TEST_ASSERT(vj_deferred_count(queue) == 0);
    
    vj_deferred_destroy(queue);
}

static void test_deferred_add(void) {
    VjDeferredQueue* queue = vj_deferred_create();
    
    bool ok = vj_deferred_add(queue, deferred_add_fn, (void*)10);
    TEST_ASSERT(ok);
    TEST_ASSERT(vj_deferred_count(queue) == 1);
    
    ok = vj_deferred_add(queue, deferred_add_fn, (void*)20);
    TEST_ASSERT(ok);
    TEST_ASSERT(vj_deferred_count(queue) == 2);
    
    vj_deferred_destroy(queue);
}

static void test_deferred_process(void) {
    VjDeferredQueue* queue = vj_deferred_create();
    
    deferred_sum = 0;
    
    vj_deferred_add(queue, deferred_add_fn, (void*)10);
    vj_deferred_add(queue, deferred_add_fn, (void*)20);
    vj_deferred_add(queue, deferred_add_fn, (void*)30);
    
    vj_deferred_process(queue);
    
    TEST_ASSERT(deferred_sum == 60);
    
    // Should not process again
    deferred_sum = 0;
    vj_deferred_process(queue);
    TEST_ASSERT(deferred_sum == 0);
    
    // Should not add after processing
    bool const ok = vj_deferred_add(queue, deferred_add_fn, (void*)100);
    TEST_ASSERT(!ok);
    
    vj_deferred_destroy(queue);
}

// ============================================================================
// Static Lazy Macro Tests
// ============================================================================

static void* static_test_init(void* ctx) {
    static int value = 42;
    (void)ctx;
    return &value;
}

VJ_LAZY_STATIC(int, my_static_value, static_test_init, nullptr)

static void test_lazy_static_macro(void) {
    int const* val = my_static_value_get();
    TEST_ASSERT(val != nullptr);
    TEST_ASSERT(*val == 42);
    
    // Same pointer each time
    int const* val2 = my_static_value_get();
    TEST_ASSERT(val2 == val);
}

// ============================================================================
// Main
// ============================================================================

static void run_once_cell_tests(void) {
    printf("Once Cell Tests:\n");
    TEST_RUN(test_once_cell_basic);
    TEST_RUN(test_once_get_if_ready);
    TEST_RUN(test_once_reset);
    TEST_RUN(test_once_null_init);
}

static void run_lazy_pointer_tests(void) {
    // Lazy pointer tests
    printf("\nLazy Pointer Tests:\n");
    TEST_RUN(test_lazy_ptr_basic);
    TEST_RUN(test_lazy_ptr_if_ready);
}

static void run_lazy_value_tests(void) {
    // Lazy value tests
    printf("\nLazy Value Tests:\n");
    TEST_RUN(test_lazy_value_basic);
    TEST_RUN(test_lazy_value_force);
}

static void run_lazy_array_tests(void) {
    // Lazy array tests
    printf("\nLazy Array Tests:\n");
    TEST_RUN(test_lazy_array_basic);
    TEST_RUN(test_lazy_array_get);
    TEST_RUN(test_lazy_array_get_if_ready);
    TEST_RUN(test_lazy_array_prefetch);
    TEST_RUN(test_lazy_array_out_of_bounds);
}

static void run_singleton_tests(void) {
    // Singleton tests
    printf("\nSingleton Tests:\n");
    TEST_RUN(test_singleton_basic);
    TEST_RUN(test_singleton_destroy);
}

static void run_deferred_tests(void) {
    // Deferred queue tests
    printf("\nDeferred Queue Tests:\n");
    TEST_RUN(test_deferred_basic);
    TEST_RUN(test_deferred_add);
    TEST_RUN(test_deferred_process);
}

static void run_static_macro_tests(void) {
    // Static macro tests
    printf("\nStatic Macro Tests:\n");
    TEST_RUN(test_lazy_static_macro);
}

int main(void) {
    printf("Lazy Initialization Tests\n");
    printf("=========================\n\n");
    TEST_BEGIN();
    run_once_cell_tests();
    run_lazy_pointer_tests();
    run_lazy_value_tests();
    run_lazy_array_tests();
    run_singleton_tests();
    run_deferred_tests();
    run_static_macro_tests();
    
    TEST_END();
}

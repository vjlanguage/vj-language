/**
 * @file test_lazy_init.cpp
 * @brief Tests for lazy initialization module
 */

#include "doctest/doctest.h"

#include <atomic>
#include <cstdint>
#include "vj/lazy_init.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>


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

TEST_CASE("once_cell_basic") {
    VjOnceCell cell = VJ_ONCE_CELL_INIT;
    
    REQUIRE(!vj_once_is_ready(&cell));
    
    init_call_count = 0;
    int* val = static_cast<int*>(vj_once_get(&cell, test_init_fn, (void*)42));
    
    REQUIRE(val != nullptr);
    REQUIRE(*val == 42);
    REQUIRE(init_call_count == 1);
    REQUIRE(vj_once_is_ready(&cell));
    
    // Second call should return same value without calling init
    int const* val2 = static_cast<int*>(vj_once_get(&cell, test_init_fn, (void*)99));
    REQUIRE(val2 == val);
    REQUIRE(*val2 == 42);  // Original value
    REQUIRE(init_call_count == 1);  // Not called again
    
    free(val);
}

TEST_CASE("once_get_if_ready") {
    VjOnceCell cell = VJ_ONCE_CELL_INIT;
    
    // Before init
    REQUIRE(vj_once_get_if_ready(&cell) == nullptr);
    
    // After init
    int* val = static_cast<int*>(vj_once_get(&cell, test_init_fn, (void*)1));
    REQUIRE(vj_once_get_if_ready(&cell) == val);
    
    free(val);
}

TEST_CASE("once_reset") {
    VjOnceCell cell = VJ_ONCE_CELL_INIT;
    
    int* val1 = static_cast<int*>(vj_once_get(&cell, test_init_fn, (void*)10));
    REQUIRE(*val1 == 10);
    
    vj_once_reset(&cell);
    REQUIRE(!vj_once_is_ready(&cell));
    free(val1);
    
    int* val2 = static_cast<int*>(vj_once_get(&cell, test_init_fn, (void*)20));
    REQUIRE(*val2 == 20);
    
    free(val2);
}

TEST_CASE("once_null_init") {
    VjOnceCell cell = VJ_ONCE_CELL_INIT;

    void const* val = vj_once_get(&cell, test_init_null, nullptr);
    REQUIRE(val == nullptr);
    REQUIRE(atomic_load(&cell.state) == VJ_LAZY_ERROR);
}

// ============================================================================
// Lazy Pointer Tests
// ============================================================================

TEST_CASE("lazy_ptr_basic") {
    VjLazyPtr lazy = VJ_LAZY_PTR_INIT(100);
    
    REQUIRE(!vj_lazy_ptr_is_allocated(&lazy));

    void const* ptr = vj_lazy_ptr_get(&lazy);
    REQUIRE(ptr != nullptr);
    REQUIRE(vj_lazy_ptr_is_allocated(&lazy));
    
    // Second call returns same pointer
    void const* ptr2 = vj_lazy_ptr_get(&lazy);
    REQUIRE(ptr2 == ptr);
    
    vj_lazy_ptr_free(&lazy);
    REQUIRE(!vj_lazy_ptr_is_allocated(&lazy));
}

TEST_CASE("lazy_ptr_if_ready") {
    VjLazyPtr lazy = VJ_LAZY_PTR_INIT(50);
    
    REQUIRE(vj_lazy_ptr_get_if_ready(&lazy) == nullptr);

    void const* ptr = vj_lazy_ptr_get(&lazy);
    REQUIRE(vj_lazy_ptr_get_if_ready(&lazy) == ptr);
    
    vj_lazy_ptr_free(&lazy);
}

// ============================================================================
// Lazy Value Tests
// ============================================================================

TEST_CASE("lazy_value_basic") {
    destroy_count = 0;
    
    VjLazyValue lazy{};
    vj_lazy_init(&lazy, test_init_fn, (void*)42, test_destroy);
    
    REQUIRE(vj_lazy_get_if_ready(&lazy) == nullptr);

    int const* val = static_cast<int*>(vj_lazy_get(&lazy));
    REQUIRE(val != nullptr);
    REQUIRE(*val == 42);

    int const* val2 = static_cast<int*>(vj_lazy_get(&lazy));
    REQUIRE(val2 == val);
    
    vj_lazy_destroy(&lazy);
    REQUIRE(destroy_count == 1);
}

TEST_CASE("lazy_value_force") {
    destroy_count = 0;
    init_call_count = 0;
    
    VjLazyValue lazy{};
    vj_lazy_init(&lazy, test_init_fn, (void*)1, test_destroy);
    
    vj_lazy_get(&lazy);
    REQUIRE(init_call_count == 1);
    
    // Force recompute
    lazy.context = (void*)2;  // Change context
    vj_lazy_force(&lazy);
    REQUIRE(init_call_count == 2);
    REQUIRE(destroy_count == 1);  // Old value destroyed
    
    vj_lazy_destroy(&lazy);
}

// ============================================================================
// Lazy Array Tests
// ============================================================================

TEST_CASE("lazy_array_basic") {
    VjLazyArray* array = vj_lazy_array_create(10, sizeof(int),
                                              elem_init_fn, nullptr, free);
    REQUIRE(array != nullptr);
    REQUIRE(array->capacity == 10);
    REQUIRE(vj_lazy_array_count_ready(array) == 0);
    
    vj_lazy_array_destroy(array);
}

TEST_CASE("lazy_array_get") {
    VjLazyArray* array = vj_lazy_array_create(10, sizeof(int),
                                              elem_init_fn, nullptr, free);
    
    // Get element - should initialize
    int const* val = static_cast<int*>(vj_lazy_array_get(array, 3));
    REQUIRE(val != nullptr);
    REQUIRE(*val == 30);  // index * 10
    REQUIRE(vj_lazy_array_is_ready(array, 3));
    REQUIRE(vj_lazy_array_count_ready(array) == 1);
    
    // Get same element again
    int const* val2 = static_cast<int*>(vj_lazy_array_get(array, 3));
    REQUIRE(val2 == val);
    
    // Get different element
    int const* val5 = static_cast<int*>(vj_lazy_array_get(array, 5));
    REQUIRE(*val5 == 50);
    REQUIRE(vj_lazy_array_count_ready(array) == 2);
    
    vj_lazy_array_destroy(array);
}

TEST_CASE("lazy_array_get_if_ready") {
    VjLazyArray* array = vj_lazy_array_create(10, sizeof(int),
                                              elem_init_fn, nullptr, free);
    
    // Not yet initialized
    REQUIRE(vj_lazy_array_get_if_ready(array, 0) == nullptr);
    
    // Initialize
    vj_lazy_array_get(array, 0);
    
    // Now ready
    REQUIRE(vj_lazy_array_get_if_ready(array, 0) != nullptr);
    
    vj_lazy_array_destroy(array);
}

TEST_CASE("lazy_array_prefetch") {
    VjLazyArray* array = vj_lazy_array_create(10, sizeof(int),
                                              elem_init_fn, nullptr, free);
    
    REQUIRE(vj_lazy_array_count_ready(array) == 0);
    
    // Prefetch first 5 elements
    vj_lazy_array_prefetch(array, 0, 5);
    
    REQUIRE(vj_lazy_array_count_ready(array) == 5);
    REQUIRE(vj_lazy_array_is_ready(array, 0));
    REQUIRE(vj_lazy_array_is_ready(array, 4));
    REQUIRE(!vj_lazy_array_is_ready(array, 5));
    
    vj_lazy_array_destroy(array);
}

TEST_CASE("lazy_array_out_of_bounds") {
    VjLazyArray* array = vj_lazy_array_create(5, sizeof(int),
                                              elem_init_fn, nullptr, free);
    
    REQUIRE(vj_lazy_array_get(array, 100) == nullptr);
    REQUIRE(!vj_lazy_array_is_ready(array, 100));
    
    vj_lazy_array_destroy(array);
}

// ============================================================================
// Singleton Tests
// ============================================================================

TEST_CASE("singleton_basic") {
    // Clean up any previous state
    vj_singleton_destroy_all();
    
    static VjLazySingleton singleton = {};
    destroy_count = 0;
    init_call_count = 0;

    int const* instance =
        static_cast<int*>(vj_singleton_get(&singleton, test_init_fn, (void*)99, test_destroy));
    REQUIRE(instance != nullptr);
    REQUIRE(*instance == 99);
    REQUIRE(init_call_count == 1);
    
    // Get again - same instance
    int const* instance2 =
        static_cast<int*>(vj_singleton_get(&singleton, test_init_fn, (void*)1, test_destroy));
    REQUIRE(instance2 == instance);
    REQUIRE(init_call_count == 1);  // Not called again
    
    vj_singleton_destroy_all();
    REQUIRE(destroy_count == 1);
}

TEST_CASE("singleton_destroy") {
    static VjLazySingleton singleton = {};
    destroy_count = 0;
    
    vj_singleton_get(&singleton, test_init_fn, (void*)1, test_destroy);
    
    vj_singleton_destroy(&singleton);
    REQUIRE(destroy_count == 1);
}

// ============================================================================
// Deferred Queue Tests
// ============================================================================

static int deferred_sum = 0;

static void* deferred_add_fn(void* ctx) {
    deferred_sum += (int)(uintptr_t)ctx;
    return nullptr;
}

TEST_CASE("deferred_basic") {
    VjDeferredQueue* queue = vj_deferred_create();
    REQUIRE(queue != nullptr);
    REQUIRE(vj_deferred_count(queue) == 0);
    
    vj_deferred_destroy(queue);
}

TEST_CASE("deferred_add") {
    VjDeferredQueue* queue = vj_deferred_create();
    
    bool ok = vj_deferred_add(queue, deferred_add_fn, (void*)10);
    REQUIRE(ok);
    REQUIRE(vj_deferred_count(queue) == 1);
    
    ok = vj_deferred_add(queue, deferred_add_fn, (void*)20);
    REQUIRE(ok);
    REQUIRE(vj_deferred_count(queue) == 2);
    
    vj_deferred_destroy(queue);
}

TEST_CASE("deferred_process") {
    VjDeferredQueue* queue = vj_deferred_create();
    
    deferred_sum = 0;
    
    vj_deferred_add(queue, deferred_add_fn, (void*)10);
    vj_deferred_add(queue, deferred_add_fn, (void*)20);
    vj_deferred_add(queue, deferred_add_fn, (void*)30);
    
    vj_deferred_process(queue);
    
    REQUIRE(deferred_sum == 60);
    
    // Should not process again
    deferred_sum = 0;
    vj_deferred_process(queue);
    REQUIRE(deferred_sum == 0);
    
    // Should not add after processing
    bool const ok = vj_deferred_add(queue, deferred_add_fn, (void*)100);
    REQUIRE(!ok);
    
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

TEST_CASE("lazy_static_macro") {
    int const* val = my_static_value_get();
    REQUIRE(val != nullptr);
    REQUIRE(*val == 42);
    
    // Same pointer each time
    int const* val2 = my_static_value_get();
    REQUIRE(val2 == val);
}


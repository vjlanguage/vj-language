/**
 * @file test_mem_integration.cpp
 * @brief Integration tests for memory optimization modules
 * 
 * This file tests lazy init features.
 */

#ifdef _WIN32
#include <malloc.h>
#elif defined(__APPLE__)
#include <malloc/_malloc.h>
#else
#include <stdlib.h>
#endif
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>

#include "vj/lazy_init.hpp"

namespace {

// Simple cache-aligned allocation for testing (without full cache_opt)
#define CACHE_LINE_SIZE 64

void* cache_alloc_simple(size_t size) {
    void* ptr = nullptr;
#ifdef _WIN32
    ptr = _aligned_malloc(size, CACHE_LINE_SIZE);
#elif defined(__APPLE__) || defined(__linux__)
    if (posix_memalign(&ptr, CACHE_LINE_SIZE, size) != 0) {
        return nullptr;
    }
#else
    ptr = aligned_alloc(CACHE_LINE_SIZE, (size + CACHE_LINE_SIZE - 1) & ~(CACHE_LINE_SIZE - 1));
#endif
    return ptr;
}

void cache_free_simple(void* ptr) {
#ifdef _WIN32
    _aligned_free(ptr);
#else
    free(ptr);
#endif
}

// ============================================================================
// Test Framework
// ============================================================================

int tests_run = 0;
int tests_passed = 0;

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
    if (static_cast<bool>(cond) == false) { \
        printf("FAILED at %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::abort(); \
    } \
} while(0)

// ============================================================================
// Integration Test: Lazy Cache-Aligned Allocation
// ============================================================================

void* create_cache_aligned_buffer(void* ctx) {
    size_t const size = *static_cast<size_t const*>(ctx);
    return cache_alloc_simple(size);
}

void test_lazy_cache_alloc(void) {
    VjOnceCell cell = VJ_ONCE_CELL_INIT;
    size_t buffer_size = 256;

    void* buf = vj_once_get(&cell, create_cache_aligned_buffer, &buffer_size);
    TEST_ASSERT(buf != nullptr);
    TEST_ASSERT(((uintptr_t)buf % CACHE_LINE_SIZE) == 0);
    
    // Second call returns same buffer
    void const* buf2 = vj_once_get(&cell, create_cache_aligned_buffer, &buffer_size);
    TEST_ASSERT(buf2 == buf);
    
    cache_free_simple(buf);
}

// ============================================================================
// Integration Test: Lazy Array with Cache-Aligned Elements
// ============================================================================

void* create_cache_elem(size_t index, void* ctx) {
    (void)ctx;
    void* ptr = cache_alloc_simple(64);
    if (ptr) {
        memset(ptr, (int)(index & 0xFF), 64);
    }
    return ptr;
}

void test_lazy_cache_array(void) {
    VjLazyArray* arr = vj_lazy_array_create(10, 64, 
                                            create_cache_elem, 
                                            nullptr, cache_free_simple);
    TEST_ASSERT(arr != nullptr);
    
    // Access elements on demand
    void const* elem0 = vj_lazy_array_get(arr, 0);
    void const* elem5 = vj_lazy_array_get(arr, 5);

    TEST_ASSERT(elem0 != nullptr);
    TEST_ASSERT(elem5 != nullptr);
    
    // Verify cache alignment
    TEST_ASSERT(((uintptr_t)elem0 % CACHE_LINE_SIZE) == 0);
    TEST_ASSERT(((uintptr_t)elem5 % CACHE_LINE_SIZE) == 0);
    
    // Only 2 elements should be initialized
    TEST_ASSERT(vj_lazy_array_count_ready(arr) == 2);
    
    vj_lazy_array_destroy(arr);
}

// ============================================================================
// Integration Test: Deferred Tasks with Simple Array
// ============================================================================

int* g_task_arr = nullptr;
int g_task_count = 0;

void* fill_array_task(void* ctx) {
    int const value = *static_cast<int const*>(ctx);
    if (g_task_arr) {
        g_task_arr[g_task_count] = value;
    }
    g_task_count++;
    return nullptr;
}

void test_deferred_cache_updates(void) {
    g_task_arr = static_cast<int*>(calloc(100, sizeof(int)));
    TEST_ASSERT(g_task_arr != nullptr);
    
    VjDeferredQueue* queue = vj_deferred_create();
    TEST_ASSERT(queue != nullptr);
    int task_values[10] = {};
    
    // Queue up some insertions
    for (int i = 0; i < 10; i++) {
        task_values[i] = i * 100;
        vj_deferred_add(queue, fill_array_task, &task_values[i]);
    }
    
    TEST_ASSERT(vj_deferred_count(queue) == 10);
    
    // Process all
    g_task_count = 0;
    vj_deferred_process(queue);
    TEST_ASSERT(g_task_count == 10);
    
    // Verify array has all entries
    for (int i = 0; i < 10; i++) {
        TEST_ASSERT(g_task_arr[i] == i * 100);
    }
    
    vj_deferred_destroy(queue);
    free(g_task_arr);
    g_task_arr = nullptr;
}

// ============================================================================
// Integration Test: Singleton with Simple Data
// ============================================================================

typedef struct TestSingletonData {
    double values[50];
} TestSingletonData;

int g_singleton_init_count = 0;

void* create_singleton_data(void* ctx) {
    (void)ctx;
    g_singleton_init_count++;
    return calloc(1, sizeof(TestSingletonData));
}

void destroy_singleton_data(void* ptr) {
    free(ptr);
}

void test_singleton_cache_array(void) {
    vj_singleton_destroy_all();
    g_singleton_init_count = 0;
    
    static VjLazySingleton singleton = {};
    
    TestSingletonData* data1 = static_cast<TestSingletonData*>(vj_singleton_get(&singleton, 
                                                create_singleton_data, 
                                                nullptr, 
                                                destroy_singleton_data));
    TEST_ASSERT(data1 != nullptr);
    TEST_ASSERT(g_singleton_init_count == 1);
    
    // Insert data
    data1->values[0] = 3.14159;
    data1->values[25] = 2.71828;
    
    // Get again - should be same instance
    TestSingletonData const* data2 = static_cast<TestSingletonData*>(
        vj_singleton_get(&singleton, create_singleton_data, nullptr, destroy_singleton_data));
    TEST_ASSERT(data2 == data1);
    TEST_ASSERT(g_singleton_init_count == 1);
    
    // Data should still be there
    TEST_ASSERT(data2->values[0] > 3.14 && data2->values[0] < 3.15);
    TEST_ASSERT(data2->values[25] > 2.71 && data2->values[25] < 2.72);
    
    vj_singleton_destroy_all();
}

// ============================================================================
// Integration Test: Lazy Values with Computation
// ============================================================================

void* compute_expensive_value(void* ctx) {
    int* result = static_cast<int*>(malloc(sizeof(int)));
    if (result) {
        int const base = *static_cast<int const*>(ctx);
        // Simulate expensive computation
        *result = (base * base) + (base * 2) + 1;
    }
    return result;
}

void test_lazy_values_array(void) {
    VjLazyValue values[5] = {};
    int contexts[5] = {};
    for (int i = 0; i < 5; ++i) {
        contexts[i] = i * 10;
        vj_lazy_init(&values[i], compute_expensive_value,
                     &contexts[i], std::free);
    }
    
    // Access only some values
    int const* v0 = static_cast<int*>(vj_lazy_get(&values[0]));
    int const* v3 = static_cast<int*>(vj_lazy_get(&values[3]));

    TEST_ASSERT(v0 != nullptr);
    TEST_ASSERT(v3 != nullptr);
    
    // Verify computations: n^2 + 2n + 1 = (n+1)^2
    // v0: 0^2 + 0*2 + 1 = 1
    // v3: 30^2 + 30*2 + 1 = 900 + 60 + 1 = 961
    TEST_ASSERT(*v0 == 1);
    TEST_ASSERT(*v3 == 961);
    
    // Values 1,2,4 should not be computed
    TEST_ASSERT(vj_lazy_get_if_ready(&values[1]) == nullptr);
    TEST_ASSERT(vj_lazy_get_if_ready(&values[2]) == nullptr);
    TEST_ASSERT(vj_lazy_get_if_ready(&values[4]) == nullptr);
    
    // Cleanup
    for (int i = 0; i < 5; i++) {
        vj_lazy_destroy(&values[i]);
    }
}

// ============================================================================
// Integration Test: Full Workflow with Lazy and Cache-Aligned Alloc
// ============================================================================

void* alloc_cache_buffer(void* ctx) {
    size_t const size = *static_cast<size_t const*>(ctx);
    return cache_alloc_simple(size);
}

void test_full_lazy_cache_workflow(void) {
    // Test lazy initialization with cache-aligned allocation
    VjOnceCell cells[5] = {
        VJ_ONCE_CELL_INIT, VJ_ONCE_CELL_INIT, VJ_ONCE_CELL_INIT,
        VJ_ONCE_CELL_INIT, VJ_ONCE_CELL_INIT
    };
    size_t sizes[5] = {128, 0, 256, 0, 512};
    
    // Only initialize some
    void* buf0 = vj_once_get(&cells[0], alloc_cache_buffer, &sizes[0]);
    void* buf2 = vj_once_get(&cells[2], alloc_cache_buffer, &sizes[2]);
    void* buf4 = vj_once_get(&cells[4], alloc_cache_buffer, &sizes[4]);

    TEST_ASSERT(buf0 != nullptr);
    TEST_ASSERT(buf2 != nullptr);
    TEST_ASSERT(buf4 != nullptr);
    
    // All should be cache-aligned
    TEST_ASSERT(((uintptr_t)buf0 % CACHE_LINE_SIZE) == 0);
    TEST_ASSERT(((uintptr_t)buf2 % CACHE_LINE_SIZE) == 0);
    TEST_ASSERT(((uintptr_t)buf4 % CACHE_LINE_SIZE) == 0);
    
    // Cells 1 and 3 should not be ready
    TEST_ASSERT(!vj_once_is_ready(&cells[1]));
    TEST_ASSERT(!vj_once_is_ready(&cells[3]));
    
    // Cells 0, 2, 4 should be ready
    TEST_ASSERT(vj_once_is_ready(&cells[0]));
    TEST_ASSERT(vj_once_is_ready(&cells[2]));
    TEST_ASSERT(vj_once_is_ready(&cells[4]));
    
    // Use the buffers
    memset(buf0, 0xAA, 128);
    memset(buf2, 0xBB, 256);
    memset(buf4, 0xCC, 512);
    
    // Verify
    TEST_ASSERT(((unsigned char*)buf0)[0] == 0xAA);
    TEST_ASSERT(((unsigned char*)buf2)[127] == 0xBB);
    TEST_ASSERT(((unsigned char*)buf4)[511] == 0xCC);
    
    // Cleanup
    cache_free_simple(buf0);
    cache_free_simple(buf2);
    cache_free_simple(buf4);
}

// ============================================================================
// Stress Test: Many Lazy Initializations
// ============================================================================

void* stress_alloc(void* ctx) {
    size_t const size = *static_cast<size_t const*>(ctx);
    return malloc(size);
}

void test_stress_lazy_init(void) {
    VjOnceCell cells[100] = {};
    void* ptrs[100] = {}; // NOLINT(misc-const-correctness): pointers are populated and freed below.
    size_t sizes[100] = {};

    for (int i = 0; i < 100; i++) {
        vj_once_reset(&cells[i]);
    }
    
    // Initialize all lazily
    for (int i = 0; i < 100; i++) {
        sizes[i] = 16U + static_cast<size_t>(i);
        ptrs[i] = vj_once_get(&cells[i], stress_alloc, &sizes[i]);
        TEST_ASSERT(ptrs[i] != nullptr);
    }
    
    // Verify all are ready
    for (int i = 0; i < 100; i++) {
        TEST_ASSERT(vj_once_is_ready(&cells[i]));
        void const* check = vj_once_get(&cells[i], stress_alloc, &sizes[i]);
        TEST_ASSERT(check == ptrs[i]);
    }
    
    // Cleanup
    for (int i = 0; i < 100; i++) {
        free(ptrs[i]);
    }
}

// ============================================================================
// Main
// ============================================================================

} // namespace

int main(void) {
    printf("Memory Integration Tests\n");
    printf("========================\n\n");
    
    TEST_BEGIN();
    
    printf("Lazy + Cache Allocation:\n");
    TEST_RUN(test_lazy_cache_alloc);
    
    printf("\nLazy + Cache Array:\n");
    TEST_RUN(test_lazy_cache_array);
    
    printf("\nDeferred + Cache Updates:\n");
    TEST_RUN(test_deferred_cache_updates);
    
    printf("\nSingleton + Cache Array:\n");
    TEST_RUN(test_singleton_cache_array);
    
    printf("\nLazy Values Array:\n");
    TEST_RUN(test_lazy_values_array);
    
    printf("\nFull Lazy+Cache Workflow:\n");
    TEST_RUN(test_full_lazy_cache_workflow);
    
    printf("\nStress Test (Lazy Init):\n");
    TEST_RUN(test_stress_lazy_init);

    TEST_END();
}

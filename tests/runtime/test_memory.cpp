// Memory Management tests for vjlanguage
#include "../test.h"
#include "vj/memory.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>


// ============================================================================
// Basic Allocation Tests
// ============================================================================

static void test_alloc_basic(void) {
    void* ptr = vj_alloc(64);
    TEST_ASSERT(ptr != nullptr, "vj_alloc should return non-null");
    
    // Write some data
    memset(ptr, 0xAB, 64);
    
    vj_free(ptr, 64);
}

static void test_alloc_zero(void) {
    void* ptr = vj_alloc(0);
    // Zero allocation behavior is implementation-defined
    // but shouldn't crash
    if (ptr) vj_free(ptr, 0);
}

static void test_calloc_basic(void) {
    int* arr = (int*)vj_calloc(10, sizeof(int));
    TEST_ASSERT(arr != nullptr, "vj_calloc should return non-null");
    
    // Check all are zeroed
    for (int i = 0; i < 10; i++) {
        TEST_ASSERT(arr[i] == 0, "vj_calloc should zero memory");
    }
    
    vj_free(arr, 10 * sizeof(int));
}

static void test_realloc_grow(void) {
    void* ptr = vj_alloc(32);
    TEST_ASSERT(ptr != nullptr, "initial alloc should succeed");
    
    memset(ptr, 0xCD, 32);

    void* new_ptr = vj_realloc(ptr, 32, 128);
    TEST_ASSERT(new_ptr != nullptr, "realloc should succeed");
    
    // First 32 bytes should be preserved
    unsigned char const* bytes = (unsigned char*)new_ptr;
    TEST_ASSERT(bytes[0] == 0xCD, "realloc should preserve data");
    TEST_ASSERT(bytes[31] == 0xCD, "realloc should preserve data");
    
    vj_free(new_ptr, 128);
}

static void test_realloc_shrink(void) {
    void* ptr = vj_alloc(128);
    TEST_ASSERT(ptr != nullptr, "initial alloc should succeed");
    
    memset(ptr, 0xEF, 128);

    void* new_ptr = vj_realloc(ptr, 128, 32);
    TEST_ASSERT(new_ptr != nullptr, "realloc shrink should succeed");
    
    vj_free(new_ptr, 32);
}

// ============================================================================
// Memory Statistics Tests
// ============================================================================

static void test_memory_stats_tracking(void) {
    vj_memory_reset_stats();
    
    VjMemoryStats stats;
    vj_memory_get_stats(&stats);
    TEST_ASSERT(stats.current_usage == 0, "should start with 0 usage");

    void* ptr = vj_alloc(100);
    vj_memory_get_stats(&stats);
    TEST_ASSERT(stats.current_usage >= 100, "usage should increase");
    TEST_ASSERT(stats.allocation_count >= 1, "should track allocation count");
    
    vj_free(ptr, 100);
    vj_memory_get_stats(&stats);
    TEST_ASSERT(stats.deallocation_count >= 1, "should track deallocation");
}

static void test_memory_stats_peak(void) {
    vj_memory_reset_stats();
    
    // Allocate some memory
    void* ptr1 = vj_alloc(500);
    void* ptr2 = vj_alloc(500);

    VjMemoryStats stats;
    vj_memory_get_stats(&stats);
    size_t const peak = stats.peak_usage;
    TEST_ASSERT(peak >= 1000, "peak should reflect allocations");
    
    // Free one
    vj_free(ptr1, 500);
    
    vj_memory_get_stats(&stats);
    TEST_ASSERT(stats.peak_usage == peak, "peak should not decrease");
    
    vj_free(ptr2, 500);
}

// ============================================================================
// Memory Pool Tests
// ============================================================================

static void test_pool_create(void) {
    VjMemoryPool* pool = vj_pool_create(64, 10);
    TEST_ASSERT(pool != nullptr, "pool creation should succeed");
    
    vj_pool_destroy(pool);
}

static void test_pool_alloc_free(void) {
    VjMemoryPool* pool = vj_pool_create(32, 5);
    TEST_ASSERT(pool != nullptr, "pool creation should succeed");
    
    // Allocate from pool
    void const* ptr1 = vj_pool_alloc(pool);
    void* ptr2 = vj_pool_alloc(pool);
    void const* ptr3 = vj_pool_alloc(pool);

    TEST_ASSERT(ptr1 != nullptr, "pool alloc 1 should succeed");
    TEST_ASSERT(ptr2 != nullptr, "pool alloc 2 should succeed");
    TEST_ASSERT(ptr3 != nullptr, "pool alloc 3 should succeed");
    TEST_ASSERT(ptr1 != ptr2, "allocations should be different");
    TEST_ASSERT(ptr2 != ptr3, "allocations should be different");
    
    // Free back to pool
    vj_pool_free(pool, ptr2);
    
    // Should reuse freed block
    void const* ptr4 = vj_pool_alloc(pool);
    TEST_ASSERT(ptr4 == ptr2, "should reuse freed block");
    
    vj_pool_destroy(pool);
}

static void test_pool_exhaust(void) {
    VjMemoryPool* pool = vj_pool_create(16, 3);
    TEST_ASSERT(pool != nullptr, "pool creation should succeed");

    void const* ptr1 = vj_pool_alloc(pool);
    void const* ptr2 = vj_pool_alloc(pool);
    void const* ptr3 = vj_pool_alloc(pool);

    TEST_ASSERT(ptr1 != nullptr, "alloc 1 should succeed");
    TEST_ASSERT(ptr2 != nullptr, "alloc 2 should succeed");
    TEST_ASSERT(ptr3 != nullptr, "alloc 3 should succeed");
    
    // Pool exhausted
    void const* ptr4 = vj_pool_alloc(pool);
    TEST_ASSERT(ptr4 == nullptr, "alloc from exhausted pool should fail");
    
    vj_pool_destroy(pool);
}

// ============================================================================
// Arena Allocator Tests
// ============================================================================

static void test_arena_create(void) {
    VjArena* arena = vj_arena_create(1024);
    TEST_ASSERT(arena != nullptr, "arena creation should succeed");
    
    vj_arena_destroy(arena);
}

static void test_arena_alloc(void) {
    VjArena* arena = vj_arena_create(1024);
    TEST_ASSERT(arena != nullptr, "arena creation should succeed");

    void const* ptr1 = vj_arena_alloc(arena, 100);
    void const* ptr2 = vj_arena_alloc(arena, 200);
    void const* ptr3 = vj_arena_alloc(arena, 50);

    TEST_ASSERT(ptr1 != nullptr, "arena alloc 1 should succeed");
    TEST_ASSERT(ptr2 != nullptr, "arena alloc 2 should succeed");
    TEST_ASSERT(ptr3 != nullptr, "arena alloc 3 should succeed");
    
    // All should be sequential (with alignment)
    TEST_ASSERT(ptr1 < ptr2, "allocations should be sequential");
    TEST_ASSERT(ptr2 < ptr3, "allocations should be sequential");
    
    vj_arena_destroy(arena);
}

static void test_arena_reset(void) {
    VjArena* arena = vj_arena_create(1024);

    void const* ptr1 = vj_arena_alloc(arena, 100);
    vj_arena_alloc(arena, 200);
    
    // Reset arena
    vj_arena_reset(arena);
    
    // Should reuse from beginning
    void const* ptr2 = vj_arena_alloc(arena, 100);
    TEST_ASSERT(ptr1 == ptr2, "after reset, should reuse from start");
    
    vj_arena_destroy(arena);
}

static void test_arena_large_alloc(void) {
    VjArena* arena = vj_arena_create(64);  // Small initial size
    
    // Allocate more than initial size
    void const* ptr = vj_arena_alloc(arena, 256);
    TEST_ASSERT(ptr != nullptr, "large allocation should succeed");
    
    vj_arena_destroy(arena);
}

// ============================================================================
// String Interning Tests
// ============================================================================

static void test_intern_basic(void) {
    vj_intern_clear();
    
    const char* s1 = vj_intern_string("hello", 5);
    TEST_ASSERT(s1 != nullptr, "intern should succeed");
    TEST_ASSERT(strcmp(s1, "hello") == 0, "interned string should match");
    
    // Same string should return same pointer
    const char* s2 = vj_intern_string("hello", 5);
    TEST_ASSERT(s1 == s2, "same string should return same pointer");
    
    vj_intern_clear();
}

static void test_intern_different(void) {
    vj_intern_clear();
    
    const char* s1 = vj_intern_string("foo", 3);
    const char* s2 = vj_intern_string("bar", 3);
    
    TEST_ASSERT(s1 != s2, "different strings should have different pointers");
    TEST_ASSERT(strcmp(s1, "foo") == 0, "first string should match");
    TEST_ASSERT(strcmp(s2, "bar") == 0, "second string should match");
    
    vj_intern_clear();
}

static void test_intern_count(void) {
    vj_intern_clear();
    
    TEST_ASSERT(vj_intern_count() == 0, "initial count should be 0");
    
    vj_intern_string("one", 3);
    TEST_ASSERT(vj_intern_count() == 1, "count should be 1");
    
    vj_intern_string("two", 3);
    TEST_ASSERT(vj_intern_count() == 2, "count should be 2");
    
    // Same string doesn't increase count
    vj_intern_string("one", 3);
    TEST_ASSERT(vj_intern_count() == 2, "count should still be 2");
    
    vj_intern_clear();
    TEST_ASSERT(vj_intern_count() == 0, "count after clear should be 0");
}

static void test_is_interned(void) {
    vj_intern_clear();
    
    const char* s = vj_intern_string("test", 4);
    TEST_ASSERT(vj_is_interned(s) == true, "interned string should be detected");
    
    const char* local = "local";
    TEST_ASSERT(vj_is_interned(local) == false, "local string should not be interned");
    
    vj_intern_clear();
}

// ============================================================================
// Allocator Interface Tests
// ============================================================================

static void test_default_allocator(void) {
    VjAllocator const* alloc = vj_allocator_default();
    TEST_ASSERT(alloc != nullptr, "default allocator should exist");
    TEST_ASSERT(alloc->alloc != nullptr, "alloc function should exist");
    TEST_ASSERT(alloc->realloc != nullptr, "realloc function should exist");
    TEST_ASSERT(alloc->free != nullptr, "free function should exist");
}

static void test_global_allocator(void) {
    VjAllocator const* orig = vj_allocator_get_global();
    TEST_ASSERT(orig != nullptr, "global allocator should exist");
    
    // Reset to default
    vj_allocator_set_global(nullptr);
    VjAllocator const* def = vj_allocator_get_global();
    TEST_ASSERT(def == vj_allocator_default(), "should reset to default");
}

// ============================================================================
// Main
// ============================================================================

static void run_memory_allocation_tests(void) {
    TEST_RUN(test_alloc_basic);
    TEST_RUN(test_alloc_zero);
    TEST_RUN(test_calloc_basic);
    TEST_RUN(test_realloc_grow);
    TEST_RUN(test_realloc_shrink);
}

static void run_memory_statistics_tests(void) {
    TEST_RUN(test_memory_stats_tracking);
    TEST_RUN(test_memory_stats_peak);
}

static void run_memory_pool_tests(void) {
    TEST_RUN(test_pool_create);
    TEST_RUN(test_pool_alloc_free);
    TEST_RUN(test_pool_exhaust);
}

static void run_memory_arena_tests(void) {
    TEST_RUN(test_arena_create);
    TEST_RUN(test_arena_alloc);
    TEST_RUN(test_arena_reset);
    TEST_RUN(test_arena_large_alloc);
}

static void run_memory_intern_tests(void) {
    TEST_RUN(test_intern_basic);
    TEST_RUN(test_intern_different);
    TEST_RUN(test_intern_count);
    TEST_RUN(test_is_interned);
}

static void run_memory_allocator_tests(void) {
    TEST_RUN(test_default_allocator);
    TEST_RUN(test_global_allocator);
}

int main(void) {
    printf("\n=== Memory Management Tests ===\n\n");
    TEST_BEGIN();
    run_memory_allocation_tests();
    run_memory_statistics_tests();
    run_memory_pool_tests();
    run_memory_arena_tests();
    run_memory_intern_tests();
    run_memory_allocator_tests();
    TEST_END();
}

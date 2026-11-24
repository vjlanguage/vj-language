// Memory Management tests for vjlanguage
#include "doctest/doctest.h"
#include "vj/memory.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>


// ============================================================================
// Basic Allocation Tests
// ============================================================================

TEST_CASE("alloc_basic") {
    void* ptr = vj_alloc(64);
    REQUIRE(ptr != nullptr);
    
    // Write some data
    memset(ptr, 0xAB, 64);
    
    vj_free(ptr, 64);
}

TEST_CASE("alloc_zero") {
    void* ptr = vj_alloc(0);
    // Zero allocation behavior is implementation-defined
    // but shouldn't crash
    if (ptr) vj_free(ptr, 0);
}

TEST_CASE("calloc_basic") {
    int* arr = (int*)vj_calloc(10, sizeof(int));
    REQUIRE(arr != nullptr);
    
    // Check all are zeroed
    for (int i = 0; i < 10; i++) {
        REQUIRE(arr[i] == 0);
    }
    
    vj_free(arr, 10 * sizeof(int));
}

TEST_CASE("realloc_grow") {
    void* ptr = vj_alloc(32);
    REQUIRE(ptr != nullptr);
    
    memset(ptr, 0xCD, 32);

    void* new_ptr = vj_realloc(ptr, 32, 128);
    REQUIRE(new_ptr != nullptr);
    
    // First 32 bytes should be preserved
    unsigned char const* bytes = (unsigned char*)new_ptr;
    REQUIRE(bytes[0] == 0xCD);
    REQUIRE(bytes[31] == 0xCD);
    
    vj_free(new_ptr, 128);
}

TEST_CASE("realloc_shrink") {
    void* ptr = vj_alloc(128);
    REQUIRE(ptr != nullptr);
    
    memset(ptr, 0xEF, 128);

    void* new_ptr = vj_realloc(ptr, 128, 32);
    REQUIRE(new_ptr != nullptr);
    
    vj_free(new_ptr, 32);
}

// ============================================================================
// Memory Statistics Tests
// ============================================================================

TEST_CASE("memory_stats_tracking") {
    vj_memory_reset_stats();
    
    VjMemoryStats stats;
    vj_memory_get_stats(&stats);
    REQUIRE(stats.current_usage == 0);

    void* ptr = vj_alloc(100);
    vj_memory_get_stats(&stats);
    REQUIRE(stats.current_usage >= 100);
    REQUIRE(stats.allocation_count >= 1);
    
    vj_free(ptr, 100);
    vj_memory_get_stats(&stats);
    REQUIRE(stats.deallocation_count >= 1);
}

TEST_CASE("memory_stats_peak") {
    vj_memory_reset_stats();
    
    // Allocate some memory
    void* ptr1 = vj_alloc(500);
    void* ptr2 = vj_alloc(500);

    VjMemoryStats stats;
    vj_memory_get_stats(&stats);
    size_t const peak = stats.peak_usage;
    REQUIRE(peak >= 1000);
    
    // Free one
    vj_free(ptr1, 500);
    
    vj_memory_get_stats(&stats);
    REQUIRE(stats.peak_usage == peak);
    
    vj_free(ptr2, 500);
}

// ============================================================================
// Memory Pool Tests
// ============================================================================

TEST_CASE("pool_create") {
    VjMemoryPool* pool = vj_pool_create(64, 10);
    REQUIRE(pool != nullptr);
    
    vj_pool_destroy(pool);
}

TEST_CASE("pool_alloc_free") {
    VjMemoryPool* pool = vj_pool_create(32, 5);
    REQUIRE(pool != nullptr);
    
    // Allocate from pool
    void const* ptr1 = vj_pool_alloc(pool);
    void* ptr2 = vj_pool_alloc(pool);
    void const* ptr3 = vj_pool_alloc(pool);

    REQUIRE(ptr1 != nullptr);
    REQUIRE(ptr2 != nullptr);
    REQUIRE(ptr3 != nullptr);
    REQUIRE(ptr1 != ptr2);
    REQUIRE(ptr2 != ptr3);
    
    // Free back to pool
    vj_pool_free(pool, ptr2);
    
    // Should reuse freed block
    void const* ptr4 = vj_pool_alloc(pool);
    REQUIRE(ptr4 == ptr2);
    
    vj_pool_destroy(pool);
}

TEST_CASE("pool_exhaust") {
    VjMemoryPool* pool = vj_pool_create(16, 3);
    REQUIRE(pool != nullptr);

    void const* ptr1 = vj_pool_alloc(pool);
    void const* ptr2 = vj_pool_alloc(pool);
    void const* ptr3 = vj_pool_alloc(pool);

    REQUIRE(ptr1 != nullptr);
    REQUIRE(ptr2 != nullptr);
    REQUIRE(ptr3 != nullptr);
    
    // Pool exhausted
    void const* ptr4 = vj_pool_alloc(pool);
    REQUIRE(ptr4 == nullptr);
    
    vj_pool_destroy(pool);
}

// ============================================================================
// Arena Allocator Tests
// ============================================================================

TEST_CASE("arena_create") {
    VjArena* arena = vj_arena_create(1024);
    REQUIRE(arena != nullptr);
    
    vj_arena_destroy(arena);
}

TEST_CASE("arena_alloc") {
    VjArena* arena = vj_arena_create(1024);
    REQUIRE(arena != nullptr);

    void const* ptr1 = vj_arena_alloc(arena, 100);
    void const* ptr2 = vj_arena_alloc(arena, 200);
    void const* ptr3 = vj_arena_alloc(arena, 50);

    REQUIRE(ptr1 != nullptr);
    REQUIRE(ptr2 != nullptr);
    REQUIRE(ptr3 != nullptr);
    
    // All should be sequential (with alignment)
    REQUIRE(ptr1 < ptr2);
    REQUIRE(ptr2 < ptr3);
    
    vj_arena_destroy(arena);
}

TEST_CASE("arena_reset") {
    VjArena* arena = vj_arena_create(1024);

    void const* ptr1 = vj_arena_alloc(arena, 100);
    vj_arena_alloc(arena, 200);
    
    // Reset arena
    vj_arena_reset(arena);
    
    // Should reuse from beginning
    void const* ptr2 = vj_arena_alloc(arena, 100);
    REQUIRE(ptr1 == ptr2);
    
    vj_arena_destroy(arena);
}

TEST_CASE("arena_large_alloc") {
    VjArena* arena = vj_arena_create(64);  // Small initial size
    
    // Allocate more than initial size
    void const* ptr = vj_arena_alloc(arena, 256);
    REQUIRE(ptr != nullptr);
    
    vj_arena_destroy(arena);
}

// ============================================================================
// String Interning Tests
// ============================================================================

TEST_CASE("intern_basic") {
    vj_intern_clear();
    
    const char* s1 = vj_intern_string("hello", 5);
    REQUIRE(s1 != nullptr);
    REQUIRE(strcmp(s1, "hello") == 0);
    
    // Same string should return same pointer
    const char* s2 = vj_intern_string("hello", 5);
    REQUIRE(s1 == s2);
    
    vj_intern_clear();
}

TEST_CASE("intern_different") {
    vj_intern_clear();
    
    const char* s1 = vj_intern_string("foo", 3);
    const char* s2 = vj_intern_string("bar", 3);
    
    REQUIRE(s1 != s2);
    REQUIRE(strcmp(s1, "foo") == 0);
    REQUIRE(strcmp(s2, "bar") == 0);
    
    vj_intern_clear();
}

TEST_CASE("intern_count") {
    vj_intern_clear();
    
    REQUIRE(vj_intern_count() == 0);
    
    vj_intern_string("one", 3);
    REQUIRE(vj_intern_count() == 1);
    
    vj_intern_string("two", 3);
    REQUIRE(vj_intern_count() == 2);
    
    // Same string doesn't increase count
    vj_intern_string("one", 3);
    REQUIRE(vj_intern_count() == 2);
    
    vj_intern_clear();
    REQUIRE(vj_intern_count() == 0);
}

TEST_CASE("is_interned") {
    vj_intern_clear();
    
    const char* s = vj_intern_string("test", 4);
    REQUIRE(vj_is_interned(s) == true);
    
    const char* local = "local";
    REQUIRE(vj_is_interned(local) == false);
    
    vj_intern_clear();
}

// ============================================================================
// Allocator Interface Tests
// ============================================================================

TEST_CASE("default_allocator") {
    VjAllocator const* alloc = vj_allocator_default();
    REQUIRE(alloc != nullptr);
    REQUIRE(alloc->alloc != nullptr);
    REQUIRE(alloc->realloc != nullptr);
    REQUIRE(alloc->free != nullptr);
}

TEST_CASE("global_allocator") {
    VjAllocator const* orig = vj_allocator_get_global();
    REQUIRE(orig != nullptr);
    
    // Reset to default
    vj_allocator_set_global(nullptr);
    VjAllocator const* def = vj_allocator_get_global();
    REQUIRE(def == vj_allocator_default());
}


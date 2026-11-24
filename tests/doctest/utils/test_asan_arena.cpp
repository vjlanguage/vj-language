/** Focused checks for arena allocation, alignment, reset, and large blocks. */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include "doctest/doctest.h"
#include "vj/arena.hpp"


TEST_CASE("asan_test_arena_basic") {
    printf("Test 1: Basic arena allocation and deallocation...\n");
    Arena* arena = arena_create(4096);

    // Allocate multiple objects
    int* p1 = (int*)arena_alloc(arena, sizeof(int) * 10);
    char* p2 = (char*)arena_alloc(arena, 256);
    float* p3 = (float*)arena_alloc(arena, sizeof(float) * 100);

    // Use the allocations
    for (int i = 0; i < 10; i++) p1[i] = i;
    std::snprintf(p2, 256, "%s", "Hello ASAN Test");
    for (int i = 0; i < 100; i++) {
        p3[i] = 3.14F * static_cast<float>(i);
    }

    // Verify values are still accessible
    REQUIRE_MESSAGE(p1[5] == 5, "the integer allocation retains its written value");

    REQUIRE_MESSAGE(strcmp(p2, "Hello ASAN Test") == 0, "the string allocation retains its written value");

    // No use-after-free here - all freed at once via arena_destroy
    arena_destroy(arena);
    printf("✓ Test 1 passed\n");
}

TEST_CASE("asan_test_arena_aligned_alloc") {
    printf("Test 2: Arena aligned allocation...\n");
    Arena* arena = arena_create(4096);

    // Allocate with alignment
    void const* p1 = arena_alloc_aligned(arena, 256, 64);   // 64-byte alignment
    void const* p2 = arena_alloc_aligned(arena, 512, 128);  // 128-byte alignment
    void const* p3 = arena_alloc_aligned(arena, 100, 32);   // 32-byte alignment

    // Verify alignment
    REQUIRE_MESSAGE((uintptr_t)p1 % 64 == 0, "the allocation is 64-byte aligned");
    REQUIRE_MESSAGE((uintptr_t)p2 % 128 == 0, "the allocation is 128-byte aligned");
    REQUIRE_MESSAGE((uintptr_t)p3 % 32 == 0, "the allocation is 32-byte aligned");

    arena_destroy(arena);
    printf("✓ Test 2 passed\n");
}

TEST_CASE("asan_test_arena_reset") {
    printf("Test 3: Arena reset functionality...\n");
    Arena* arena = arena_create(2048);

    // First allocation round
    int* p1 = (int*)arena_alloc(arena, sizeof(int) * 100);
    for (int i = 0; i < 100; i++) p1[i] = i;

    size_t const used_after_first = arena_total_used(arena);
    printf("  - Used after first alloc: %zu bytes\n", used_after_first);

    // Reset arena
    arena_reset(arena);

    size_t const used_after_reset = arena_total_used(arena);
    printf("  - Used after reset: %zu bytes\n", used_after_reset);

    REQUIRE_MESSAGE(used_after_reset < used_after_first, "reset reduces the arena usage");

    // Second allocation round (should reuse memory)
    int* p2 = (int*)arena_alloc(arena, sizeof(int) * 50);
    for (int i = 0; i < 50; i++) p2[i] = i * 2;

    // Verify second allocation works
    REQUIRE_MESSAGE(p2[25] == 50, "the arena can be reused after reset");

    arena_destroy(arena);
    printf("✓ Test 3 passed\n");
}

TEST_CASE("asan_test_arena_large_allocation") {
    printf("Test 4: Arena with large allocations (multiple blocks)...\n");
    Arena* arena = arena_create(1024); // Small initial block

    // Allocate more than initial block size
    char* large_buf = (char*)arena_alloc(arena, 5000);

    // Fill with data
    for (int i = 0; i < 5000; i++) {
        large_buf[i] = (char)(i % 256);
    }

    // Verify data integrity
    for (int i = 0; i < 5000; i++) {
        REQUIRE_MESSAGE(large_buf[i] == (char)(i % 256), "large allocations retain their data");
    }

    arena_destroy(arena);
    printf("✓ Test 4 passed\n");
}

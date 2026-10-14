#include "../test.h"
#include "vj/arena.hpp"

#include <cstdio>
#include <cstdint>
#include <cstring>


static void test_arena_create(void) {
    Arena* arena = arena_create(0);
    TEST_ASSERT(arena != nullptr, "arena_create should not return nullptr");
    arena_destroy(arena);
}

static void test_arena_alloc(void) {
    Arena* arena = arena_create(1024);

    int* a = (int*)arena_alloc(arena, sizeof(int));
    TEST_ASSERT(a != nullptr, "should allocate int");
    *a = 42;
    TEST_ASSERT(*a == 42, "should be able to write to allocation");

    char* str = (char*)arena_alloc(arena, 100);
    TEST_ASSERT(str != nullptr, "should allocate string");
    std::snprintf(str, 100, "%s", "Hello Arena");
    TEST_ASSERT(strcmp(str, "Hello Arena") == 0, "string should be correct");

    arena_destroy(arena);
}

static void test_arena_multiple_blocks(void) {
    Arena* arena = arena_create(64); // Small block size

    // Allocate more than one block
    for (int i = 0; i < 10; i++) {
        void const* ptr = arena_alloc(arena, 32);
        TEST_ASSERT(ptr != nullptr, "should allocate successfully");
    }

    size_t const total = arena_total_allocated(arena);
    TEST_ASSERT(total >= 320, "should have allocated multiple blocks");

    arena_destroy(arena);
}

static void test_arena_large_allocation(void) {
    Arena* arena = arena_create(1024);

    // Allocate larger than block size
    void const* ptr = arena_alloc(arena, 2048);
    TEST_ASSERT(ptr != nullptr, "should allocate large block");

    arena_destroy(arena);
}

static void test_arena_reset(void) {
    Arena* arena = arena_create(1024);

    // Allocate some memory
    for (int i = 0; i < 5; i++) {
        arena_alloc(arena, 100);
    }

    size_t const used_before = arena_total_used(arena);
    TEST_ASSERT(used_before >= 500, "should have used memory");

    arena_reset(arena);

    size_t const used_after = arena_total_used(arena);
    TEST_ASSERT(used_after == 0, "should have reset usage");

    // Should be able to allocate again
    void const* ptr = arena_alloc(arena, 50);
    TEST_ASSERT(ptr != nullptr, "should allocate after reset");

    arena_destroy(arena);
}

static void test_arena_reset_multiple_blocks(void) {
    Arena* arena = arena_create(64);

    // Force multiple blocks, then ensure reset clears usage across the whole chain.
    for (int i = 0; i < 10; i++) {
        void const* ptr = arena_alloc(arena, 32);
        TEST_ASSERT(ptr != nullptr, "should allocate across multiple blocks");
    }

    size_t const used_before = arena_total_used(arena);
    TEST_ASSERT(used_before > 0, "should have used memory before reset");

    arena_reset(arena);

    size_t const used_after = arena_total_used(arena);
    TEST_ASSERT(used_after == 0, "reset should clear used bytes on all blocks");

    void const* ptr = arena_alloc(arena, 32);
    TEST_ASSERT(ptr != nullptr, "should allocate after multi-block reset");

    arena_destroy(arena);
}

static void test_arena_aligned_alloc(void) {
    Arena* arena = arena_create(1024);

    arena_alloc_aligned(arena, 1, 1); // Allocate unaligned
    void const* ptr2 = arena_alloc_aligned(arena, 1, 8);
    void const* ptr3 = arena_alloc_aligned(arena, 1, 16);

    TEST_ASSERT((uintptr_t)ptr2 % 8 == 0, "ptr2 should be 8-byte aligned");
    TEST_ASSERT((uintptr_t)ptr3 % 16 == 0, "ptr3 should be 16-byte aligned");

    arena_destroy(arena);
}

static void test_arena_statistics(void) {
    Arena* arena = arena_create(1024);

    arena_alloc(arena, 100);
    arena_alloc(arena, 200);

    size_t const used = arena_total_used(arena);
    size_t const allocated = arena_total_allocated(arena);

    TEST_ASSERT(used >= 300, "used should be at least 300");
    TEST_ASSERT(allocated >= 1024, "allocated should be at least 1024");
    TEST_ASSERT(allocated >= used, "allocated should be >= used");

    arena_destroy(arena);
}

static void run_arena_basic_tests(void) {
    TEST_RUN(test_arena_create);
    TEST_RUN(test_arena_alloc);
    TEST_RUN(test_arena_multiple_blocks);
    TEST_RUN(test_arena_large_allocation);
}

static void run_arena_reset_tests(void) {
    TEST_RUN(test_arena_reset);
    TEST_RUN(test_arena_reset_multiple_blocks);
    TEST_RUN(test_arena_aligned_alloc);
    TEST_RUN(test_arena_statistics);
}

int main(void) {
    TEST_BEGIN();

    run_arena_basic_tests();
    run_arena_reset_tests();

    TEST_END();
}

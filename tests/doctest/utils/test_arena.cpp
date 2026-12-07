#include "doctest/doctest.h"
#include "vj/arena.hpp"

#include <cstdio>
#include <cstdint>
#include <cstring>


TEST_CASE("arena_create") {
    Arena* arena = arena_create(0);
    REQUIRE(arena != nullptr);
    arena_destroy(arena);
}

TEST_CASE("arena_alloc") {
    Arena* arena = arena_create(1024);

    int* a = (int*)arena_alloc(arena, sizeof(int));
    REQUIRE(a != nullptr);
    *a = 42;
    REQUIRE(*a == 42);

    char* str = (char*)arena_alloc(arena, 100);
    REQUIRE(str != nullptr);
    std::snprintf(str, 100, "%s", "Hello Arena");
    REQUIRE(strcmp(str, "Hello Arena") == 0);

    arena_destroy(arena);
}

TEST_CASE("arena_multiple_blocks") {
    Arena* arena = arena_create(64); // Small block size

    // Allocate more than one block
    for (int i = 0; i < 10; i++) {
        void const* ptr = arena_alloc(arena, 32);
        REQUIRE(ptr != nullptr);
    }

    size_t const total = arena_total_allocated(arena);
    REQUIRE(total >= 320);

    arena_destroy(arena);
}

TEST_CASE("arena_large_allocation") {
    Arena* arena = arena_create(1024);

    // Allocate larger than block size
    void const* ptr = arena_alloc(arena, 2048);
    REQUIRE(ptr != nullptr);

    arena_destroy(arena);
}

TEST_CASE("arena_reset") {
    Arena* arena = arena_create(1024);

    // Allocate some memory
    for (int i = 0; i < 5; i++) {
        arena_alloc(arena, 100);
    }

    size_t const used_before = arena_total_used(arena);
    REQUIRE(used_before >= 500);

    arena_reset(arena);

    size_t const used_after = arena_total_used(arena);
    REQUIRE(used_after == 0);

    // Should be able to allocate again
    void const* ptr = arena_alloc(arena, 50);
    REQUIRE(ptr != nullptr);

    arena_destroy(arena);
}

TEST_CASE("arena_reset_multiple_blocks") {
    Arena* arena = arena_create(64);

    // Force multiple blocks, then ensure reset clears usage across the whole chain.
    for (int i = 0; i < 10; i++) {
        void const* ptr = arena_alloc(arena, 32);
        REQUIRE(ptr != nullptr);
    }

    size_t const used_before = arena_total_used(arena);
    REQUIRE(used_before > 0);

    arena_reset(arena);

    size_t const used_after = arena_total_used(arena);
    REQUIRE(used_after == 0);

    void const* ptr = arena_alloc(arena, 32);
    REQUIRE(ptr != nullptr);

    arena_destroy(arena);
}

TEST_CASE("arena_aligned_alloc") {
    Arena* arena = arena_create(1024);

    arena_alloc_aligned(arena, 1, 1); // Allocate unaligned
    void const* ptr2 = arena_alloc_aligned(arena, 1, 8);
    void const* ptr3 = arena_alloc_aligned(arena, 1, 16);

    REQUIRE((uintptr_t)ptr2 % 8 == 0);
    REQUIRE((uintptr_t)ptr3 % 16 == 0);

    void const* ptr64 = arena_alloc_aligned(arena, 17, 64);
    void const* ptr128 = arena_alloc_aligned(arena, 33, 128);
    REQUIRE((uintptr_t)ptr64 % 64 == 0);
    REQUIRE((uintptr_t)ptr128 % 128 == 0);
    size_t const allocated_before_reset = arena_total_allocated(arena);
    arena_reset(arena);
    REQUIRE(arena_total_used(arena) == 0);
    void const* reused = arena_alloc_aligned(arena, 17, 64);
    REQUIRE(reused != nullptr);
    REQUIRE((uintptr_t)reused % 64 == 0);
    REQUIRE(arena_total_allocated(arena) == allocated_before_reset);

    arena_destroy(arena);
}

TEST_CASE("arena_statistics") {
    Arena* arena = arena_create(1024);

    arena_alloc(arena, 100);
    arena_alloc(arena, 200);

    size_t const used = arena_total_used(arena);
    size_t const allocated = arena_total_allocated(arena);

    REQUIRE(used >= 300);
    REQUIRE(allocated >= 1024);
    REQUIRE(allocated >= used);

    arena_destroy(arena);
}


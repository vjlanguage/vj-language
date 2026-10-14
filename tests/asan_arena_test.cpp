/**
 * ASAN Test: AST Arena Memory Management (Use-After-Free Detection)
 * Verifies that AST node lifetimes are correctly managed via Arena allocations.
 *
 * Build with: clang -fsanitize=address -g -fno-omit-frame-pointer -I./include tests/asan_arena_test.c src/utils/arena.c -o asan_test
 * Run with: ASAN_OPTIONS=detect_leaks=1 ./asan_test
 */

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include "vj/arena.hpp"


namespace {

void test_arena_basic(void) {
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
    if (p1[5] != 5) {
        fprintf(stderr, "ERROR: p1[5] incorrect\n");
        std::abort();
    }

    if (strcmp(p2, "Hello ASAN Test") != 0) {
        fprintf(stderr, "ERROR: p2 value incorrect\n");
        std::abort();
    }

    // No use-after-free here - all freed at once via arena_destroy
    arena_destroy(arena);
    printf("✓ Test 1 passed\n");
}

void test_arena_aligned_alloc(void) {
    printf("Test 2: Arena aligned allocation...\n");
    Arena* arena = arena_create(4096);

    // Allocate with alignment
    void const* p1 = arena_alloc_aligned(arena, 256, 64);   // 64-byte alignment
    void const* p2 = arena_alloc_aligned(arena, 512, 128);  // 128-byte alignment
    void const* p3 = arena_alloc_aligned(arena, 100, 32);   // 32-byte alignment

    // Verify alignment
    if ((uintptr_t)p1 % 64 != 0) {
        fprintf(stderr, "ERROR: p1 not properly aligned\n");
        std::abort();
    }
    if ((uintptr_t)p2 % 128 != 0) {
        fprintf(stderr, "ERROR: p2 not properly aligned\n");
        std::abort();
    }
    if ((uintptr_t)p3 % 32 != 0) {
        fprintf(stderr, "ERROR: p3 not properly aligned\n");
        std::abort();
    }

    arena_destroy(arena);
    printf("✓ Test 2 passed\n");
}

void test_arena_reset(void) {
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

    if (used_after_reset >= used_after_first) {
        fprintf(stderr, "ERROR: Arena not properly reset\n");
        std::abort();
    }

    // Second allocation round (should reuse memory)
    int* p2 = (int*)arena_alloc(arena, sizeof(int) * 50);
    for (int i = 0; i < 50; i++) p2[i] = i * 2;

    // Verify second allocation works
    if (p2[25] != 50) {
        fprintf(stderr, "ERROR: p2 value incorrect after reset\n");
        std::abort();
    }

    arena_destroy(arena);
    printf("✓ Test 3 passed\n");
}

void test_arena_large_allocation(void) {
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
        if (large_buf[i] != (char)(i % 256)) {
            fprintf(stderr, "ERROR: Large buffer data corrupted at offset %d\n", i);
            std::abort();
        }
    }

    arena_destroy(arena);
    printf("✓ Test 4 passed\n");
}

} // namespace

int main(void) {
    printf("\n=== AST Arena ASAN Memory Test ===\n\n");

    test_arena_basic();
    test_arena_aligned_alloc();
    test_arena_reset();
    test_arena_large_allocation();

    printf("\n✓✓✓ All ASAN tests passed - no use-after-free detected\n\n");
    return 0;
}

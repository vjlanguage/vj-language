/**
 * @file test_cache_opt.cpp
 * @brief Tests for cache optimization module
 */

#include <cstdint>
#include "vj/cache_opt.hpp"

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
    if (static_cast<bool>(cond) == false) { \
        printf("FAILED at %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::abort(); \
    } \
} while(0)

// ============================================================================
// Cache Allocation Tests
// ============================================================================

static void test_cache_alloc(void) {
    void* ptr = vj_cache_alloc(100);
    TEST_ASSERT(ptr != nullptr);
    TEST_ASSERT(((uintptr_t)ptr % VJ_CACHE_LINE_SIZE) == 0);
    
    vj_cache_free(ptr);
}

static void test_cache_calloc(void) {
    void* ptr = vj_cache_calloc(100);
    TEST_ASSERT(ptr != nullptr);
    TEST_ASSERT(((uintptr_t)ptr % VJ_CACHE_LINE_SIZE) == 0);
    
    // Should be zeroed
    char const* bytes = static_cast<char*>(ptr);
    for (int i = 0; i < 100; i++) {
        TEST_ASSERT(bytes[i] == 0);
    }
    
    vj_cache_free(ptr);
}

static void test_cache_realloc(void) {
    void* ptr = vj_cache_alloc(100);
    TEST_ASSERT(ptr != nullptr);
    
    memset(ptr, 'A', 100);

    void* new_ptr = vj_cache_realloc(ptr, 200);
    TEST_ASSERT(new_ptr != nullptr);
    TEST_ASSERT(((uintptr_t)new_ptr % VJ_CACHE_LINE_SIZE) == 0);
    
    // First 100 bytes should be preserved
    char const* bytes = static_cast<char*>(new_ptr);
    TEST_ASSERT(bytes[0] == 'A');
    TEST_ASSERT(bytes[99] == 'A');
    
    vj_cache_free(new_ptr);
}

// ============================================================================
// Cache Array Tests
// ============================================================================

static void test_cache_array_init(void) {
    VjCacheArray array;
    bool const ok = vj_cache_array_init(&array, sizeof(int), 16);
    TEST_ASSERT(ok);
    TEST_ASSERT(array.data != nullptr);
    TEST_ASSERT(array.capacity >= 16);
    TEST_ASSERT(array.elem_size == sizeof(int));
    
    vj_cache_array_destroy(&array);
}

static void test_cache_array_push(void) {
    VjCacheArray array;
    vj_cache_array_init(&array, sizeof(int), 4);
    
    for (int i = 0; i < 10; i++) {
        bool const ok = vj_cache_array_push(&array, &i);
        TEST_ASSERT(ok);
    }
    
    TEST_ASSERT(array.count == 10);
    
    vj_cache_array_destroy(&array);
}

static void test_cache_array_get(void) {
    VjCacheArray array;
    vj_cache_array_init(&array, sizeof(int), 16);
    
    for (int i = 0; i < 10; i++) {
        vj_cache_array_push(&array, &i);
    }
    
    for (int i = 0; i < 10; i++) {
        int const* val = static_cast<int*>(vj_cache_array_get(&array, i));
        TEST_ASSERT(val != nullptr);
        TEST_ASSERT(*val == i);
    }
    
    // Out of bounds
    TEST_ASSERT(vj_cache_array_get(&array, 100) == nullptr);
    
    vj_cache_array_destroy(&array);
}

static void test_cache_array_prefetch(void) {
    VjCacheArray array;
    vj_cache_array_init(&array, sizeof(int), 100);
    
    for (int i = 0; i < 100; i++) {
        vj_cache_array_push(&array, &i);
    }
    
    // Should not crash
    vj_cache_array_prefetch(&array, 0, 50);
    vj_cache_array_prefetch(&array, 50, 100);
    
    vj_cache_array_destroy(&array);
}

static void test_cache_array_clear(void) {
    VjCacheArray array;
    vj_cache_array_init(&array, sizeof(int), 16);
    
    for (int i = 0; i < 10; i++) {
        vj_cache_array_push(&array, &i);
    }
    
    TEST_ASSERT(array.count == 10);
    
    vj_cache_array_clear(&array);
    TEST_ASSERT(array.count == 0);
    
    vj_cache_array_destroy(&array);
}

// ============================================================================
// Cache Hash Table Tests
// ============================================================================

static uint64_t int_hash(const void* key) {
    return (uint64_t)(uintptr_t)key * 2654435761;
}

static bool int_eq(const void* a, const void* b) {
    return a == b;
}

static void* test_tag(int value) {
    static uintptr_t tags[1001] = {};
    return &tags[value];
}

static void test_cache_hash_init(void) {
    VjCacheHashTable table;
    bool const ok = vj_cache_hash_init(&table, 16, int_hash, int_eq);
    TEST_ASSERT(ok);
    TEST_ASSERT(table.entries != nullptr);
    TEST_ASSERT(table.capacity >= 16);
    TEST_ASSERT(table.count == 0);
    
    vj_cache_hash_destroy(&table);
}

static void test_cache_hash_put_get(void) {
    VjCacheHashTable table;
    vj_cache_hash_init(&table, 16, int_hash, int_eq);
    
    // Insert
    bool ok = vj_cache_hash_put(&table, (void*)1, (void*)100);
    TEST_ASSERT(ok);
    ok = vj_cache_hash_put(&table, (void*)2, (void*)200);
    TEST_ASSERT(ok);
    ok = vj_cache_hash_put(&table, (void*)3, (void*)300);
    TEST_ASSERT(ok);
    
    TEST_ASSERT(table.count == 3);
    
    // Get
    void const* val = vj_cache_hash_get(&table, (void*)1);
    TEST_ASSERT((uintptr_t)val == 100);
    val = vj_cache_hash_get(&table, (void*)2);
    TEST_ASSERT((uintptr_t)val == 200);
    val = vj_cache_hash_get(&table, (void*)3);
    TEST_ASSERT((uintptr_t)val == 300);
    
    // Not found
    val = vj_cache_hash_get(&table, (void*)4);
    TEST_ASSERT(val == nullptr);
    
    vj_cache_hash_destroy(&table);
}

static void test_cache_hash_update(void) {
    VjCacheHashTable table;
    vj_cache_hash_init(&table, 16, int_hash, int_eq);
    
    vj_cache_hash_put(&table, (void*)1, (void*)100);
    TEST_ASSERT((uintptr_t)vj_cache_hash_get(&table, (void*)1) == 100);
    
    // Update
    vj_cache_hash_put(&table, (void*)1, (void*)999);
    TEST_ASSERT((uintptr_t)vj_cache_hash_get(&table, (void*)1) == 999);
    TEST_ASSERT(table.count == 1);  // Should not increase count
    
    vj_cache_hash_destroy(&table);
}

static void test_cache_hash_remove(void) {
    VjCacheHashTable table;
    vj_cache_hash_init(&table, 16, int_hash, int_eq);
    
    vj_cache_hash_put(&table, (void*)1, (void*)100);
    vj_cache_hash_put(&table, (void*)2, (void*)200);
    
    TEST_ASSERT(table.count == 2);
    
    bool removed = vj_cache_hash_remove(&table, (void*)1);
    TEST_ASSERT(removed);
    TEST_ASSERT(table.count == 1);
    TEST_ASSERT(vj_cache_hash_get(&table, (void*)1) == nullptr);
    TEST_ASSERT((uintptr_t)vj_cache_hash_get(&table, (void*)2) == 200);
    
    // Remove non-existent
    removed = vj_cache_hash_remove(&table, (void*)99);
    TEST_ASSERT(!removed);
    
    vj_cache_hash_destroy(&table);
}

static void test_cache_hash_contains(void) {
    VjCacheHashTable table;
    vj_cache_hash_init(&table, 16, int_hash, int_eq);
    
    vj_cache_hash_put(&table, (void*)1, (void*)100);
    
    TEST_ASSERT(vj_cache_hash_contains(&table, (void*)1));
    TEST_ASSERT(!vj_cache_hash_contains(&table, (void*)2));
    
    vj_cache_hash_destroy(&table);
}

static void test_cache_hash_grow(void) {
    VjCacheHashTable table;
    vj_cache_hash_init(&table, 4, int_hash, int_eq);
    
    // Insert enough to trigger growth
    for (int i = 1; i <= 100; i++) {
        vj_cache_hash_put(&table, test_tag(i), test_tag(i * 10));
    }
    
    TEST_ASSERT(table.count == 100);
    TEST_ASSERT(table.capacity > 4);
    
    // Verify all entries
    for (int i = 1; i <= 100; i++) {
        void const* val = vj_cache_hash_get(&table, test_tag(i));
        TEST_ASSERT(val == test_tag(i * 10));
    }
    
    vj_cache_hash_destroy(&table);
}

static void test_cache_hash_clear(void) {
    VjCacheHashTable table;
    vj_cache_hash_init(&table, 16, int_hash, int_eq);
    
    vj_cache_hash_put(&table, (void*)1, (void*)100);
    vj_cache_hash_put(&table, (void*)2, (void*)200);
    
    vj_cache_hash_clear(&table);
    TEST_ASSERT(table.count == 0);
    TEST_ASSERT(vj_cache_hash_get(&table, (void*)1) == nullptr);
    
    vj_cache_hash_destroy(&table);
}

// ============================================================================
// Hot/Cold Separation Tests
// ============================================================================

static void test_hotcold_create(void) {
    VjHotColdPair* pair = vj_hotcold_create(64, 1024);
    TEST_ASSERT(pair != nullptr);
    TEST_ASSERT(pair->hot.data != nullptr);
    TEST_ASSERT(pair->hot.size == 64);
    TEST_ASSERT(pair->cold != nullptr);
    TEST_ASSERT(pair->cold->data != nullptr);
    TEST_ASSERT(pair->cold->size == 1024);
    
    // Hot should be cache-aligned
    TEST_ASSERT(((uintptr_t)pair->hot.data % VJ_CACHE_LINE_SIZE) == 0);
    
    vj_hotcold_destroy(pair);
}

static void test_hotcold_zero_sizes(void) {
    // Only hot
    VjHotColdPair* pair = vj_hotcold_create(64, 0);
    TEST_ASSERT(pair != nullptr);
    TEST_ASSERT(pair->hot.data != nullptr);
    TEST_ASSERT(pair->cold == nullptr);
    vj_hotcold_destroy(pair);
    
    // Only cold
    pair = vj_hotcold_create(0, 1024);
    TEST_ASSERT(pair != nullptr);
    TEST_ASSERT(pair->hot.data == nullptr);
    TEST_ASSERT(pair->cold != nullptr);
    vj_hotcold_destroy(pair);
}

// ============================================================================
// SoA Tests
// ============================================================================

static void test_soa_init(void) {
    VjSoAStorage soa;
    size_t elem_sizes[] = {sizeof(int), sizeof(float), sizeof(char)};

    bool const ok = vj_soa_init(&soa, 3, elem_sizes, 10);
    TEST_ASSERT(ok);
    TEST_ASSERT(soa.column_count == 3);
    TEST_ASSERT(soa.row_count == 0);
    TEST_ASSERT(soa.row_capacity == 10);
    
    vj_soa_destroy(&soa);
}

static void test_soa_add_row(void) {
    VjSoAStorage soa;
    size_t elem_sizes[] = {sizeof(int), sizeof(float)};
    vj_soa_init(&soa, 2, elem_sizes, 10);
    
    int val_int = 42;
    float val_float = 3.14F;
    const void* columns[] = {&val_int, &val_float};

    size_t const row = vj_soa_add_row(&soa, columns);
    TEST_ASSERT(row == 0);
    TEST_ASSERT(soa.row_count == 1);
    
    vj_soa_destroy(&soa);
}

static void test_soa_get(void) {
    VjSoAStorage soa;
    size_t elem_sizes[] = {sizeof(int), sizeof(float)};
    vj_soa_init(&soa, 2, elem_sizes, 10);
    
    for (int i = 0; i < 5; i++) {
        int val_int = i * 10;
        float val_float = static_cast<float>(i) * 1.5F;
        const void* columns[] = {&val_int, &val_float};
        vj_soa_add_row(&soa, columns);
    }
    
    // Get values
    int const* int_val = static_cast<int*>(vj_soa_get(&soa, 0, 2));
    TEST_ASSERT(int_val != nullptr);
    TEST_ASSERT(*int_val == 20);

    float const* float_val = static_cast<float*>(vj_soa_get(&soa, 1, 3));
    TEST_ASSERT(float_val != nullptr);
    TEST_ASSERT(*float_val > 4.4F && *float_val < 4.6F);

    vj_soa_destroy(&soa);
}

static void test_soa_grow(void) {
    VjSoAStorage soa;
    size_t elem_sizes[] = {sizeof(int)};
    vj_soa_init(&soa, 1, elem_sizes, 4);
    
    for (int i = 0; i < 20; i++) {
        const void* columns[] = {&i};
        size_t const row = vj_soa_add_row(&soa, columns);
        TEST_ASSERT(row != (size_t)-1);
    }
    
    TEST_ASSERT(soa.row_count == 20);
    TEST_ASSERT(soa.row_capacity >= 20);
    
    vj_soa_destroy(&soa);
}

static void test_soa_prefetch(void) {
    VjSoAStorage soa;
    size_t elem_sizes[] = {sizeof(int)};
    vj_soa_init(&soa, 1, elem_sizes, 100);
    
    for (int i = 0; i < 100; i++) {
        const void* columns[] = {&i};
        vj_soa_add_row(&soa, columns);
    }
    
    // Should not crash
    vj_soa_prefetch_column(&soa, 0, 0, 50);
    
    vj_soa_destroy(&soa);
}

// ============================================================================
// Cache Analysis Tests
// ============================================================================

static void test_cache_analyze_sequential(void) {
    VjCacheStats stats;
    
    // Small data that fits in L1
    vj_cache_analyze_sequential(1024, sizeof(int), 1000, &stats);
    TEST_ASSERT(stats.accesses == 1000);
    TEST_ASSERT(stats.hit_ratio > 0.9);  // Should have good hit ratio
    
    // Large data that doesn't fit
    vj_cache_analyze_sequential(100 * static_cast<size_t>(1024) * 1024, sizeof(int), 10000, &stats);
    TEST_ASSERT(stats.hit_ratio < 0.9);  // Lower hit ratio expected
}

static void test_cache_analyze_random(void) {
    VjCacheStats stats;
    
    // Small data
    vj_cache_analyze_random(1024, sizeof(int), 1000, &stats);
    TEST_ASSERT(stats.accesses == 1000);
    
    // Large data - should have lower hit ratio than sequential
    vj_cache_analyze_random(100 * static_cast<size_t>(1024) * 1024, sizeof(int), 10000, &stats);
    TEST_ASSERT(stats.hit_ratio < 0.5);  // Poor hit ratio for large random
}

static void test_cache_block_size(void) {
    size_t const block_l1 = vj_cache_block_size(sizeof(int), 1);
    size_t const block_l2 = vj_cache_block_size(sizeof(int), 2);
    size_t const block_l3 = vj_cache_block_size(sizeof(int), 3);

    // L1 should have smallest block, L3 largest
    TEST_ASSERT(block_l1 > 0);
    TEST_ASSERT(block_l2 > block_l1);
    TEST_ASSERT(block_l3 > block_l2);
}

// ============================================================================
// Main
// ============================================================================

static void run_cache_allocation_tests(void) {
    // Allocation tests
    printf("Allocation Tests:\n");
    TEST_RUN(test_cache_alloc);
    TEST_RUN(test_cache_calloc);
    TEST_RUN(test_cache_realloc);
}

static void run_cache_array_tests(void) {
    // Array tests
    printf("\nArray Tests:\n");
    TEST_RUN(test_cache_array_init);
    TEST_RUN(test_cache_array_push);
    TEST_RUN(test_cache_array_get);
    TEST_RUN(test_cache_array_prefetch);
    TEST_RUN(test_cache_array_clear);
}

static void run_cache_hash_tests(void) {
    // Hash table tests
    printf("\nHash Table Tests:\n");
    TEST_RUN(test_cache_hash_init);
    TEST_RUN(test_cache_hash_put_get);
    TEST_RUN(test_cache_hash_update);
    TEST_RUN(test_cache_hash_remove);
    TEST_RUN(test_cache_hash_contains);
    TEST_RUN(test_cache_hash_grow);
    TEST_RUN(test_cache_hash_clear);
}

static void run_cache_hotcold_soa_tests(void) {
    // Hot/Cold tests
    printf("\nHot/Cold Tests:\n");
    TEST_RUN(test_hotcold_create);
    TEST_RUN(test_hotcold_zero_sizes);
    
    // SoA tests
    printf("\nSoA Tests:\n");
    TEST_RUN(test_soa_init);
    TEST_RUN(test_soa_add_row);
    TEST_RUN(test_soa_get);
    TEST_RUN(test_soa_grow);
    TEST_RUN(test_soa_prefetch);
}

static void run_cache_analysis_tests(void) {
    // Analysis tests
    printf("\nAnalysis Tests:\n");
    TEST_RUN(test_cache_analyze_sequential);
    TEST_RUN(test_cache_analyze_random);
    TEST_RUN(test_cache_block_size);
}

int main(void) {
    printf("Cache Optimization Tests\n");
    printf("========================\n\n");
    TEST_BEGIN();
    run_cache_allocation_tests();
    run_cache_array_tests();
    run_cache_hash_tests();
    run_cache_hotcold_soa_tests();
    run_cache_analysis_tests();
    
    TEST_END();
}

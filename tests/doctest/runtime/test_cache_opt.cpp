/**
 * @file test_cache_opt.cpp
 * @brief Tests for cache optimization module
 */

#include "doctest/doctest.h"

#include <cstdint>
#include "vj/cache_opt.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>


// ============================================================================
// Cache Allocation Tests
// ============================================================================

TEST_CASE("cache_alloc") {
    void* ptr = vj_cache_alloc(100);
    REQUIRE(ptr != nullptr);
    REQUIRE(((uintptr_t)ptr % VJ_CACHE_LINE_SIZE) == 0);
    
    vj_cache_free(ptr);
}

TEST_CASE("cache_calloc") {
    void* ptr = vj_cache_calloc(100);
    REQUIRE(ptr != nullptr);
    REQUIRE(((uintptr_t)ptr % VJ_CACHE_LINE_SIZE) == 0);
    
    // Should be zeroed
    char const* bytes = static_cast<char*>(ptr);
    for (int i = 0; i < 100; i++) {
        REQUIRE(bytes[i] == 0);
    }
    
    vj_cache_free(ptr);
}

TEST_CASE("cache_realloc") {
    void* ptr = vj_cache_alloc(100);
    REQUIRE(ptr != nullptr);
    
    memset(ptr, 'A', 100);

    void* new_ptr = vj_cache_realloc(ptr, 200);
    REQUIRE(new_ptr != nullptr);
    REQUIRE(((uintptr_t)new_ptr % VJ_CACHE_LINE_SIZE) == 0);
    
    // First 100 bytes should be preserved
    char const* bytes = static_cast<char*>(new_ptr);
    REQUIRE(bytes[0] == 'A');
    REQUIRE(bytes[99] == 'A');
    
    vj_cache_free(new_ptr);
}

// ============================================================================
// Cache Array Tests
// ============================================================================

TEST_CASE("cache_array_init") {
    VjCacheArray array;
    bool const ok = vj_cache_array_init(&array, sizeof(int), 16);
    REQUIRE(ok);
    REQUIRE(array.data != nullptr);
    REQUIRE(array.capacity >= 16);
    REQUIRE(array.elem_size == sizeof(int));
    
    vj_cache_array_destroy(&array);
}

TEST_CASE("cache_array_push") {
    VjCacheArray array;
    vj_cache_array_init(&array, sizeof(int), 4);
    
    for (int i = 0; i < 10; i++) {
        bool const ok = vj_cache_array_push(&array, &i);
        REQUIRE(ok);
    }
    
    REQUIRE(array.count == 10);
    
    vj_cache_array_destroy(&array);
}

TEST_CASE("cache_array_get") {
    VjCacheArray array;
    vj_cache_array_init(&array, sizeof(int), 16);
    
    for (int i = 0; i < 10; i++) {
        vj_cache_array_push(&array, &i);
    }
    
    for (int i = 0; i < 10; i++) {
        int const* val = static_cast<int*>(vj_cache_array_get(&array, i));
        REQUIRE(val != nullptr);
        REQUIRE(*val == i);
    }
    
    // Out of bounds
    REQUIRE(vj_cache_array_get(&array, 100) == nullptr);
    
    vj_cache_array_destroy(&array);
}

TEST_CASE("cache_array_prefetch") {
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

TEST_CASE("cache_array_clear") {
    VjCacheArray array;
    vj_cache_array_init(&array, sizeof(int), 16);
    
    for (int i = 0; i < 10; i++) {
        vj_cache_array_push(&array, &i);
    }
    
    REQUIRE(array.count == 10);
    
    vj_cache_array_clear(&array);
    REQUIRE(array.count == 0);
    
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

TEST_CASE("cache_hash_init") {
    VjCacheHashTable table;
    bool const ok = vj_cache_hash_init(&table, 16, int_hash, int_eq);
    REQUIRE(ok);
    REQUIRE(table.entries != nullptr);
    REQUIRE(table.capacity >= 16);
    REQUIRE(table.count == 0);
    
    vj_cache_hash_destroy(&table);
}

TEST_CASE("cache_hash_put_get") {
    VjCacheHashTable table;
    vj_cache_hash_init(&table, 16, int_hash, int_eq);
    
    // Insert
    bool ok = vj_cache_hash_put(&table, (void*)1, (void*)100);
    REQUIRE(ok);
    ok = vj_cache_hash_put(&table, (void*)2, (void*)200);
    REQUIRE(ok);
    ok = vj_cache_hash_put(&table, (void*)3, (void*)300);
    REQUIRE(ok);
    
    REQUIRE(table.count == 3);
    
    // Get
    void const* val = vj_cache_hash_get(&table, (void*)1);
    REQUIRE((uintptr_t)val == 100);
    val = vj_cache_hash_get(&table, (void*)2);
    REQUIRE((uintptr_t)val == 200);
    val = vj_cache_hash_get(&table, (void*)3);
    REQUIRE((uintptr_t)val == 300);
    
    // Not found
    val = vj_cache_hash_get(&table, (void*)4);
    REQUIRE(val == nullptr);
    
    vj_cache_hash_destroy(&table);
}

TEST_CASE("cache_hash_update") {
    VjCacheHashTable table;
    vj_cache_hash_init(&table, 16, int_hash, int_eq);
    
    vj_cache_hash_put(&table, (void*)1, (void*)100);
    REQUIRE((uintptr_t)vj_cache_hash_get(&table, (void*)1) == 100);
    
    // Update
    vj_cache_hash_put(&table, (void*)1, (void*)999);
    REQUIRE((uintptr_t)vj_cache_hash_get(&table, (void*)1) == 999);
    REQUIRE(table.count == 1);  // Should not increase count
    
    vj_cache_hash_destroy(&table);
}

TEST_CASE("cache_hash_remove") {
    VjCacheHashTable table;
    vj_cache_hash_init(&table, 16, int_hash, int_eq);
    
    vj_cache_hash_put(&table, (void*)1, (void*)100);
    vj_cache_hash_put(&table, (void*)2, (void*)200);
    
    REQUIRE(table.count == 2);
    
    bool removed = vj_cache_hash_remove(&table, (void*)1);
    REQUIRE(removed);
    REQUIRE(table.count == 1);
    REQUIRE(vj_cache_hash_get(&table, (void*)1) == nullptr);
    REQUIRE((uintptr_t)vj_cache_hash_get(&table, (void*)2) == 200);
    
    // Remove non-existent
    removed = vj_cache_hash_remove(&table, (void*)99);
    REQUIRE(!removed);
    
    vj_cache_hash_destroy(&table);
}

TEST_CASE("cache_hash_contains") {
    VjCacheHashTable table;
    vj_cache_hash_init(&table, 16, int_hash, int_eq);
    
    vj_cache_hash_put(&table, (void*)1, (void*)100);
    
    REQUIRE(vj_cache_hash_contains(&table, (void*)1));
    REQUIRE(!vj_cache_hash_contains(&table, (void*)2));
    
    vj_cache_hash_destroy(&table);
}

TEST_CASE("cache_hash_grow") {
    VjCacheHashTable table;
    vj_cache_hash_init(&table, 4, int_hash, int_eq);
    
    // Insert enough to trigger growth
    for (int i = 1; i <= 100; i++) {
        vj_cache_hash_put(&table, test_tag(i), test_tag(i * 10));
    }
    
    REQUIRE(table.count == 100);
    REQUIRE(table.capacity > 4);
    
    // Verify all entries
    for (int i = 1; i <= 100; i++) {
        void const* val = vj_cache_hash_get(&table, test_tag(i));
        REQUIRE(val == test_tag(i * 10));
    }
    
    vj_cache_hash_destroy(&table);
}

TEST_CASE("cache_hash_clear") {
    VjCacheHashTable table;
    vj_cache_hash_init(&table, 16, int_hash, int_eq);
    
    vj_cache_hash_put(&table, (void*)1, (void*)100);
    vj_cache_hash_put(&table, (void*)2, (void*)200);
    
    vj_cache_hash_clear(&table);
    REQUIRE(table.count == 0);
    REQUIRE(vj_cache_hash_get(&table, (void*)1) == nullptr);
    
    vj_cache_hash_destroy(&table);
}

// ============================================================================
// Hot/Cold Separation Tests
// ============================================================================

TEST_CASE("hotcold_create") {
    VjHotColdPair* pair = vj_hotcold_create(64, 1024);
    REQUIRE(pair != nullptr);
    REQUIRE(pair->hot.data != nullptr);
    REQUIRE(pair->hot.size == 64);
    REQUIRE(pair->cold != nullptr);
    REQUIRE(pair->cold->data != nullptr);
    REQUIRE(pair->cold->size == 1024);
    
    // Hot should be cache-aligned
    REQUIRE(((uintptr_t)pair->hot.data % VJ_CACHE_LINE_SIZE) == 0);
    
    vj_hotcold_destroy(pair);
}

TEST_CASE("hotcold_zero_sizes") {
    // Only hot
    VjHotColdPair* pair = vj_hotcold_create(64, 0);
    REQUIRE(pair != nullptr);
    REQUIRE(pair->hot.data != nullptr);
    REQUIRE(pair->cold == nullptr);
    vj_hotcold_destroy(pair);
    
    // Only cold
    pair = vj_hotcold_create(0, 1024);
    REQUIRE(pair != nullptr);
    REQUIRE(pair->hot.data == nullptr);
    REQUIRE(pair->cold != nullptr);
    vj_hotcold_destroy(pair);
}

// ============================================================================
// SoA Tests
// ============================================================================

TEST_CASE("soa_init") {
    VjSoAStorage soa;
    size_t elem_sizes[] = {sizeof(int), sizeof(float), sizeof(char)};

    bool const ok = vj_soa_init(&soa, 3, elem_sizes, 10);
    REQUIRE(ok);
    REQUIRE(soa.column_count == 3);
    REQUIRE(soa.row_count == 0);
    REQUIRE(soa.row_capacity == 10);
    
    vj_soa_destroy(&soa);
}

TEST_CASE("soa_add_row") {
    VjSoAStorage soa;
    size_t elem_sizes[] = {sizeof(int), sizeof(float)};
    vj_soa_init(&soa, 2, elem_sizes, 10);
    
    int val_int = 42;
    float val_float = 3.14F;
    const void* columns[] = {&val_int, &val_float};

    size_t const row = vj_soa_add_row(&soa, columns);
    REQUIRE(row == 0);
    REQUIRE(soa.row_count == 1);
    
    vj_soa_destroy(&soa);
}

TEST_CASE("soa_get") {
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
    REQUIRE(int_val != nullptr);
    REQUIRE(*int_val == 20);

    float const* float_val = static_cast<float*>(vj_soa_get(&soa, 1, 3));
    REQUIRE(float_val != nullptr);
    REQUIRE(static_cast<bool>(*float_val > 4.4F && *float_val < 4.6F));

    vj_soa_destroy(&soa);
}

TEST_CASE("soa_grow") {
    VjSoAStorage soa;
    size_t elem_sizes[] = {sizeof(int)};
    vj_soa_init(&soa, 1, elem_sizes, 4);
    
    for (int i = 0; i < 20; i++) {
        const void* columns[] = {&i};
        size_t const row = vj_soa_add_row(&soa, columns);
        REQUIRE(row != (size_t)-1);
    }
    
    REQUIRE(soa.row_count == 20);
    REQUIRE(soa.row_capacity >= 20);
    
    vj_soa_destroy(&soa);
}

TEST_CASE("soa_prefetch") {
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

TEST_CASE("cache_analyze_sequential") {
    VjCacheStats stats;
    
    // Small data that fits in L1
    vj_cache_analyze_sequential(1024, sizeof(int), 1000, &stats);
    REQUIRE(stats.accesses == 1000);
    REQUIRE(stats.hit_ratio > 0.9);  // Should have good hit ratio
    
    // Large data that doesn't fit
    vj_cache_analyze_sequential(100 * static_cast<size_t>(1024) * 1024, sizeof(int), 10000, &stats);
    REQUIRE(stats.hit_ratio < 0.9);  // Lower hit ratio expected
}

TEST_CASE("cache_analyze_random") {
    VjCacheStats stats;
    
    // Small data
    vj_cache_analyze_random(1024, sizeof(int), 1000, &stats);
    REQUIRE(stats.accesses == 1000);
    
    // Large data - should have lower hit ratio than sequential
    vj_cache_analyze_random(100 * static_cast<size_t>(1024) * 1024, sizeof(int), 10000, &stats);
    REQUIRE(stats.hit_ratio < 0.5);  // Poor hit ratio for large random
}

TEST_CASE("cache_block_size") {
    size_t const block_l1 = vj_cache_block_size(sizeof(int), 1);
    size_t const block_l2 = vj_cache_block_size(sizeof(int), 2);
    size_t const block_l3 = vj_cache_block_size(sizeof(int), 3);

    // L1 should have smallest block, L3 largest
    REQUIRE(block_l1 > 0);
    REQUIRE(block_l2 > block_l1);
    REQUIRE(block_l3 > block_l2);
}


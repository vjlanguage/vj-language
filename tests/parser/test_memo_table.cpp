/**
 * @file test_memo_table.cpp
 * @brief Unit tests for memoization table
 */

#include "vj/arena.hpp"
extern "C" {
#include "vj/memo_table.hpp"
}
#include "vj/parser/memo_table_impl.hpp"
#include "vj/memo_table_view.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>


// Test helper macros
#define TEST(name) [[maybe_unused]] static void test_##name(void)
#define RUN_TEST(name) do { \
    printf("Running test_%s...", #name); \
    test_##name(); \
    printf(" PASSED\n"); \
} while(0)

#define ASSERT(condition) do { \
    if (static_cast<bool>(condition) == false) { \
        fprintf(stderr, "\nAssertion failed: %s\n", #condition); \
        fprintf(stderr, "  File: %s:%d\n", __FILE__, __LINE__); \
        std::abort(); \
    } \
} while(0)

#define ASSERT_EQ(expected, actual) do { \
    if ((expected) != (actual)) { \
        fprintf(stderr, "\nAssertion failed: expected %ld, got %ld\n", \
                (long)(expected), (long)(actual)); \
        fprintf(stderr, "  File: %s:%d\n", __FILE__, __LINE__); \
        std::abort(); \
    } \
} while(0)

#define ASSERT_NULL(ptr) ASSERT((ptr) == nullptr)
#define ASSERT_NOT_NULL(ptr) ASSERT((ptr) != nullptr)

// ============================================================================
// Tests
// ============================================================================

TEST(create_and_destroy) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));
    
    vj::MemoTableGuard memo_guard(memo_table_create(&arena));
    MemoTable* memo = memo_guard.raw();
    ASSERT_NOT_NULL(memo);
    ASSERT_NOT_NULL(memo->entries);
    // Note: stats are only tracked when stats_enabled (token_count >= 1000)
    ASSERT_EQ(0, vj::parser::memo_store_count_impl(memo));

    // MemoTable itself is arena-backed, while its C++ map is heap-owned by
    // MemoTableGuard. Release that heap-owned state before invalidating the
    // arena storage that contains the table handle.
    memo_guard.reset();
    arena_destroy_contents(&arena);
}

TEST(store_and_lookup) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));
    
    MemoTable* memo = memo_table_create(&arena);
    ASSERT_NOT_NULL(memo);
    
    // Enable statistics tracking for this test
    memo_set_token_count(memo, 1000);
    
    // Store a successful parse
    ASSERT(memo_store(memo, 5, 10, 2, 25, false));
    
    // Lookup should succeed
    MemoEntry const* entry = memo_lookup(memo, 5, 10);
    ASSERT_NOT_NULL(entry);
    ASSERT_EQ(5, entry->rule_id);
    ASSERT_EQ(10, entry->start_index);
    ASSERT_EQ(2, entry->alt_taken);
    ASSERT_EQ(25, entry->end_index);
    ASSERT(!entry->failed);
    
    // Stats should be updated
    ASSERT_EQ(1, vj::parser::memo_store_count_impl(memo));
    ASSERT_EQ(1, vj::parser::memo_hit_count_impl(memo));
    ASSERT_EQ(0, vj::parser::memo_miss_count_impl(memo));
    
    arena_destroy_contents(&arena);
}

TEST(lookup_miss) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));
    
    MemoTable* memo = memo_table_create(&arena);
    ASSERT_NOT_NULL(memo);
    
    // Enable statistics tracking for this test
    memo_set_token_count(memo, 1000);
    
    // Lookup non-existent entry
    MemoEntry const* entry = memo_lookup(memo, 5, 10);
    ASSERT_NULL(entry);
    
    // Miss count should be incremented
    ASSERT_EQ(0, vj::parser::memo_hit_count_impl(memo));
    ASSERT_EQ(1, vj::parser::memo_miss_count_impl(memo));
    
    arena_destroy_contents(&arena);
}

TEST(multiple_entries) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));
    
    MemoTable* memo = memo_table_create(&arena);
    ASSERT_NOT_NULL(memo);
    
    // Enable statistics tracking for this test
    memo_set_token_count(memo, 1000);
    
    // Store multiple entries
    ASSERT(memo_store(memo, 1, 10, 0, 15, false));
    ASSERT(memo_store(memo, 2, 20, 1, 30, false));
    ASSERT(memo_store(memo, 3, 30, 2, 40, false));
    
    ASSERT_EQ(3, vj::parser::memo_store_count_impl(memo));
    ASSERT_EQ(3, memo_entry_count(memo));
    
    // Lookup all entries
    MemoEntry const* e1 = memo_lookup(memo, 1, 10);
    ASSERT_NOT_NULL(e1);
    ASSERT_EQ(0, e1->alt_taken);

    MemoEntry const* e2 = memo_lookup(memo, 2, 20);
    ASSERT_NOT_NULL(e2);
    ASSERT_EQ(1, e2->alt_taken);

    MemoEntry const* e3 = memo_lookup(memo, 3, 30);
    ASSERT_NOT_NULL(e3);
    ASSERT_EQ(2, e3->alt_taken);
    
    arena_destroy_contents(&arena);
}

TEST(failed_parse) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));
    
    MemoTable* memo = memo_table_create(&arena);
    ASSERT_NOT_NULL(memo);
    
    // Store a failed parse
    ASSERT(memo_store(memo, 5, 10, -1, 10, true));
    
    // Lookup should succeed
    MemoEntry const* entry = memo_lookup(memo, 5, 10);
    ASSERT_NOT_NULL(entry);
    ASSERT_EQ(5, entry->rule_id);
    ASSERT_EQ(10, entry->start_index);
    ASSERT_EQ(-1, entry->alt_taken);
    ASSERT(entry->failed);
    
    arena_destroy_contents(&arena);
}

TEST(same_rule_different_positions) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));
    
    MemoTable* memo = memo_table_create(&arena);
    ASSERT_NOT_NULL(memo);
    
    // Store same rule at different positions
    ASSERT(memo_store(memo, 5, 10, 0, 15, false));
    ASSERT(memo_store(memo, 5, 20, 1, 25, false));
    ASSERT(memo_store(memo, 5, 30, 2, 35, false));
    
    // All should be retrievable
    MemoEntry const* e1 = memo_lookup(memo, 5, 10);
    ASSERT_NOT_NULL(e1);
    ASSERT_EQ(0, e1->alt_taken);

    MemoEntry const* e2 = memo_lookup(memo, 5, 20);
    ASSERT_NOT_NULL(e2);
    ASSERT_EQ(1, e2->alt_taken);

    MemoEntry const* e3 = memo_lookup(memo, 5, 30);
    ASSERT_NOT_NULL(e3);
    ASSERT_EQ(2, e3->alt_taken);
    
    arena_destroy_contents(&arena);
}

TEST(different_rules_same_position) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));
    
    MemoTable* memo = memo_table_create(&arena);
    ASSERT_NOT_NULL(memo);
    
    // Store different rules at same position
    ASSERT(memo_store(memo, 1, 10, 0, 15, false));
    ASSERT(memo_store(memo, 2, 10, 1, 20, false));
    ASSERT(memo_store(memo, 3, 10, 2, 25, false));
    
    // All should be retrievable
    MemoEntry const* e1 = memo_lookup(memo, 1, 10);
    ASSERT_NOT_NULL(e1);
    ASSERT_EQ(0, e1->alt_taken);

    MemoEntry const* e2 = memo_lookup(memo, 2, 10);
    ASSERT_NOT_NULL(e2);
    ASSERT_EQ(1, e2->alt_taken);

    MemoEntry const* e3 = memo_lookup(memo, 3, 10);
    ASSERT_NOT_NULL(e3);
    ASSERT_EQ(2, e3->alt_taken);
    
    arena_destroy_contents(&arena);
}

TEST(store_with_result) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));
    
    MemoTable* memo = memo_table_create(&arena);
    ASSERT_NOT_NULL(memo);
    
    // Create a dummy result pointer
    int dummy_result = 42;
    void* result_ptr = &dummy_result;
    
    // Store entry with result
    ASSERT(memo_store_with_result(memo, 5, 10, 0, 15, false, result_ptr));
    
    // Lookup and verify result is stored
    MemoEntry const* entry = memo_lookup(memo, 5, 10);
    ASSERT_NOT_NULL(entry);
    ASSERT(entry->result == result_ptr);
    
    arena_destroy_contents(&arena);
}

TEST(clear) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));
    
    MemoTable* memo = memo_table_create(&arena);
    ASSERT_NOT_NULL(memo);
    
    // Store some entries
    ASSERT(memo_store(memo, 1, 10, 0, 15, false));
    ASSERT(memo_store(memo, 2, 20, 1, 25, false));
    ASSERT(memo_store(memo, 3, 30, 2, 35, false));
    
    ASSERT_EQ(3, memo_entry_count(memo));
    
    // Clear the table
    memo_clear(memo);
    
    // Table should be empty
    ASSERT_EQ(0, memo_entry_count(memo));
    // Note: stats are only tracked when stats_enabled (token_count >= 1000)
    ASSERT_EQ(0, vj::parser::memo_store_count_impl(memo));
    
    // Lookups should miss
    ASSERT_NULL(memo_lookup(memo, 1, 10));
    ASSERT_NULL(memo_lookup(memo, 2, 20));
    
    arena_destroy_contents(&arena);
}

TEST(hit_rate) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));
    
    MemoTable* memo = memo_table_create(&arena);
    ASSERT_NOT_NULL(memo);
    
    // Enable statistics tracking for this test
    memo_set_token_count(memo, 1000);
    
    // Store entries
    memo_store(memo, 1, 10, 0, 15, false);
    memo_store(memo, 2, 20, 1, 25, false);
    
    // 2 hits
    memo_lookup(memo, 1, 10);
    memo_lookup(memo, 2, 20);
    
    // 1 miss
    memo_lookup(memo, 3, 30);
    
    // Hit rate should be 2/3 = 0.666...
    double const hit_rate = memo_hit_rate(memo);
    ASSERT(hit_rate > 0.65 && hit_rate < 0.67);
    
    arena_destroy_contents(&arena);
}

TEST(statistics) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(64) * 1024));
    
    MemoTable* memo = memo_table_create(&arena);
    ASSERT_NOT_NULL(memo);
    
    // Enable statistics tracking for this test
    memo_set_token_count(memo, 1000);
    
    // Store 5 entries
    for (int i = 0; i < 5; i++) {
        memo_store(memo, i, static_cast<size_t>(i) * 10, i,
                   (static_cast<size_t>(i) * 10) + 5, false);
    }
    
    // 3 hits
    memo_lookup(memo, 0, 0);
    memo_lookup(memo, 1, 10);
    memo_lookup(memo, 2, 20);
    
    // 2 misses
    memo_lookup(memo, 10, 100);
    memo_lookup(memo, 11, 110);
    
    // Verify stats
    size_t hits;
    size_t misses;
    size_t stores;
    memo_get_stats(memo, &hits, &misses, &stores);
    
    ASSERT_EQ(3, hits);
    ASSERT_EQ(2, misses);
    ASSERT_EQ(5, stores);
    
    arena_destroy_contents(&arena);
}

TEST(large_scale) {
    Arena arena;
    ASSERT(arena_init(&arena, static_cast<size_t>(1024) * 1024));
    
    MemoTable* memo = memo_table_create(&arena);
    ASSERT_NOT_NULL(memo);
    
    // Store many entries
    int const num_entries = 1000;
    for (int i = 0; i < num_entries; i++) {
        memo_store(memo, i % 10, i, i % 3, i + 10, false);
    }
    
    ASSERT_EQ(num_entries, memo_entry_count(memo));
    
    // Verify random lookups
    MemoEntry const* e = memo_lookup(memo, 5, 5);
    ASSERT_NOT_NULL(e);
    ASSERT_EQ(5, e->rule_id);
    
    e = memo_lookup(memo, 7, 127);
    ASSERT_NOT_NULL(e);
    ASSERT_EQ(7, e->rule_id);
    
    arena_destroy_contents(&arena);
}

TEST(key_computation) {
    // Test that keys are different for different inputs
    unsigned long const key1 = memo_compute_key(1, 10);
    unsigned long const key2 = memo_compute_key(1, 20);
    unsigned long const key3 = memo_compute_key(2, 10);

    ASSERT(key1 != key2);
    ASSERT(key1 != key3);
    ASSERT(key2 != key3);
    
    // Same inputs should produce same key
    unsigned long const key1_again = memo_compute_key(1, 10);
    ASSERT(key1 == key1_again);
}

TEST(key_equality) {
    // Equal keys
    ASSERT(memo_keys_equal(1, 10, 1, 10));
    ASSERT(memo_keys_equal(0, 0, 0, 0));
    
    // Unequal keys
    ASSERT(!memo_keys_equal(1, 10, 1, 20));
    ASSERT(!memo_keys_equal(1, 10, 2, 10));
    ASSERT(!memo_keys_equal(1, 10, 2, 20));
}

// ============================================================================
// Main
// ============================================================================

int main(void) {
    printf("Running memoization table tests...\n\n");
    
    RUN_TEST(create_and_destroy);
    RUN_TEST(store_and_lookup);
    RUN_TEST(lookup_miss);
    RUN_TEST(multiple_entries);
    RUN_TEST(failed_parse);
    RUN_TEST(same_rule_different_positions);
    RUN_TEST(different_rules_same_position);
    RUN_TEST(store_with_result);
    RUN_TEST(clear);
    RUN_TEST(hit_rate);
    RUN_TEST(statistics);
    RUN_TEST(large_scale);
    RUN_TEST(key_computation);
    RUN_TEST(key_equality);
    
    printf("\nAll tests passed! ✓\n");
    return 0;
}

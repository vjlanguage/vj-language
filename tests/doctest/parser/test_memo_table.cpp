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

#include "doctest/doctest.h"

// ============================================================================
// Tests
// ============================================================================

TEST_CASE("create_and_destroy") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

    vj::MemoTableGuard memo_guard(memo_table_create(&arena));
    MemoTable* memo = memo_guard.raw();
    REQUIRE(memo != nullptr);
    REQUIRE(memo->entries != nullptr);
    // Note: stats are only tracked when stats_enabled (token_count >= 1000)
    REQUIRE(0 == vj::parser::memo_store_count_impl(memo));

    // MemoTable itself is arena-backed, while its C++ map is heap-owned by
    // MemoTableGuard. Release that heap-owned state before invalidating the
    // arena storage that contains the table handle.
    memo_guard.reset();
    arena_destroy_contents(&arena);
}

TEST_CASE("store_and_lookup") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

    MemoTable* memo = memo_table_create(&arena);
    REQUIRE(memo != nullptr);

    // Enable statistics tracking for this test
    memo_set_token_count(memo, 1000);

    // Store a successful parse
    REQUIRE(memo_store(memo, 5, 10, 2, 25, false));

    // Lookup should succeed
    MemoEntry const* entry = memo_lookup(memo, 5, 10);
    REQUIRE(entry != nullptr);
    REQUIRE(5 == entry->rule_id);
    REQUIRE(10 == entry->start_index);
    REQUIRE(2 == entry->alt_taken);
    REQUIRE(25 == entry->end_index);
    REQUIRE(!entry->failed);

    // Stats should be updated
    REQUIRE(1 == vj::parser::memo_store_count_impl(memo));
    REQUIRE(1 == vj::parser::memo_hit_count_impl(memo));
    REQUIRE(0 == vj::parser::memo_miss_count_impl(memo));

    arena_destroy_contents(&arena);
}

TEST_CASE("lookup_miss") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

    MemoTable* memo = memo_table_create(&arena);
    REQUIRE(memo != nullptr);

    // Enable statistics tracking for this test
    memo_set_token_count(memo, 1000);

    // Lookup non-existent entry
    MemoEntry const* entry = memo_lookup(memo, 5, 10);
    REQUIRE(entry == nullptr);

    // Miss count should be incremented
    REQUIRE(0 == vj::parser::memo_hit_count_impl(memo));
    REQUIRE(1 == vj::parser::memo_miss_count_impl(memo));

    arena_destroy_contents(&arena);
}

TEST_CASE("multiple_entries") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

    MemoTable* memo = memo_table_create(&arena);
    REQUIRE(memo != nullptr);

    // Enable statistics tracking for this test
    memo_set_token_count(memo, 1000);

    // Store multiple entries
    REQUIRE(memo_store(memo, 1, 10, 0, 15, false));
    REQUIRE(memo_store(memo, 2, 20, 1, 30, false));
    REQUIRE(memo_store(memo, 3, 30, 2, 40, false));

    REQUIRE(3 == vj::parser::memo_store_count_impl(memo));
    REQUIRE(3 == memo_entry_count(memo));

    // Lookup all entries
    MemoEntry const* e1 = memo_lookup(memo, 1, 10);
    REQUIRE(e1 != nullptr);
    REQUIRE(0 == e1->alt_taken);

    MemoEntry const* e2 = memo_lookup(memo, 2, 20);
    REQUIRE(e2 != nullptr);
    REQUIRE(1 == e2->alt_taken);

    MemoEntry const* e3 = memo_lookup(memo, 3, 30);
    REQUIRE(e3 != nullptr);
    REQUIRE(2 == e3->alt_taken);

    arena_destroy_contents(&arena);
}

TEST_CASE("failed_parse") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

    MemoTable* memo = memo_table_create(&arena);
    REQUIRE(memo != nullptr);

    // Store a failed parse
    REQUIRE(memo_store(memo, 5, 10, -1, 10, true));

    // Lookup should succeed
    MemoEntry const* entry = memo_lookup(memo, 5, 10);
    REQUIRE(entry != nullptr);
    REQUIRE(5 == entry->rule_id);
    REQUIRE(10 == entry->start_index);
    REQUIRE(-1 == entry->alt_taken);
    REQUIRE(entry->failed);

    arena_destroy_contents(&arena);
}

TEST_CASE("same_rule_different_positions") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

    MemoTable* memo = memo_table_create(&arena);
    REQUIRE(memo != nullptr);

    // Store same rule at different positions
    REQUIRE(memo_store(memo, 5, 10, 0, 15, false));
    REQUIRE(memo_store(memo, 5, 20, 1, 25, false));
    REQUIRE(memo_store(memo, 5, 30, 2, 35, false));

    // All should be retrievable
    MemoEntry const* e1 = memo_lookup(memo, 5, 10);
    REQUIRE(e1 != nullptr);
    REQUIRE(0 == e1->alt_taken);

    MemoEntry const* e2 = memo_lookup(memo, 5, 20);
    REQUIRE(e2 != nullptr);
    REQUIRE(1 == e2->alt_taken);

    MemoEntry const* e3 = memo_lookup(memo, 5, 30);
    REQUIRE(e3 != nullptr);
    REQUIRE(2 == e3->alt_taken);

    arena_destroy_contents(&arena);
}

TEST_CASE("different_rules_same_position") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

    MemoTable* memo = memo_table_create(&arena);
    REQUIRE(memo != nullptr);

    // Store different rules at same position
    REQUIRE(memo_store(memo, 1, 10, 0, 15, false));
    REQUIRE(memo_store(memo, 2, 10, 1, 20, false));
    REQUIRE(memo_store(memo, 3, 10, 2, 25, false));

    // All should be retrievable
    MemoEntry const* e1 = memo_lookup(memo, 1, 10);
    REQUIRE(e1 != nullptr);
    REQUIRE(0 == e1->alt_taken);

    MemoEntry const* e2 = memo_lookup(memo, 2, 10);
    REQUIRE(e2 != nullptr);
    REQUIRE(1 == e2->alt_taken);

    MemoEntry const* e3 = memo_lookup(memo, 3, 10);
    REQUIRE(e3 != nullptr);
    REQUIRE(2 == e3->alt_taken);

    arena_destroy_contents(&arena);
}

TEST_CASE("store_with_result") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

    MemoTable* memo = memo_table_create(&arena);
    REQUIRE(memo != nullptr);

    // Create a dummy result pointer
    int dummy_result = 42;
    void* result_ptr = &dummy_result;

    // Store entry with result
    REQUIRE(memo_store_with_result(memo, 5, 10, 0, 15, false, result_ptr));

    // Lookup and verify result is stored
    MemoEntry const* entry = memo_lookup(memo, 5, 10);
    REQUIRE(entry != nullptr);
    REQUIRE(entry->result == result_ptr);

    arena_destroy_contents(&arena);
}

TEST_CASE("clear") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

    MemoTable* memo = memo_table_create(&arena);
    REQUIRE(memo != nullptr);

    // Store some entries
    REQUIRE(memo_store(memo, 1, 10, 0, 15, false));
    REQUIRE(memo_store(memo, 2, 20, 1, 25, false));
    REQUIRE(memo_store(memo, 3, 30, 2, 35, false));

    REQUIRE(3 == memo_entry_count(memo));

    // Clear the table
    memo_clear(memo);

    // Table should be empty
    REQUIRE(0 == memo_entry_count(memo));
    // Note: stats are only tracked when stats_enabled (token_count >= 1000)
    REQUIRE(0 == vj::parser::memo_store_count_impl(memo));

    // Lookups should miss
    REQUIRE(memo_lookup(memo, 1, 10) == nullptr);
    REQUIRE(memo_lookup(memo, 2, 20) == nullptr);

    arena_destroy_contents(&arena);
}

TEST_CASE("hit_rate") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

    MemoTable* memo = memo_table_create(&arena);
    REQUIRE(memo != nullptr);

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
    REQUIRE((hit_rate > 0.65 && hit_rate < 0.67));

    arena_destroy_contents(&arena);
}

TEST_CASE("statistics") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(64) * 1024));

    MemoTable* memo = memo_table_create(&arena);
    REQUIRE(memo != nullptr);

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

    REQUIRE(3 == hits);
    REQUIRE(2 == misses);
    REQUIRE(5 == stores);

    arena_destroy_contents(&arena);
}

TEST_CASE("large_scale") {
    Arena arena;
    REQUIRE(arena_init(&arena, static_cast<size_t>(1024) * 1024));

    MemoTable* memo = memo_table_create(&arena);
    REQUIRE(memo != nullptr);

    // Store many entries
    int const num_entries = 1000;
    for (int i = 0; i < num_entries; i++) {
        memo_store(memo, i % 10, i, i % 3, i + 10, false);
    }

    REQUIRE(num_entries == memo_entry_count(memo));

    // Verify random lookups
    MemoEntry const* e = memo_lookup(memo, 5, 5);
    REQUIRE(e != nullptr);
    REQUIRE(5 == e->rule_id);

    e = memo_lookup(memo, 7, 127);
    REQUIRE(e != nullptr);
    REQUIRE(7 == e->rule_id);

    arena_destroy_contents(&arena);
}

TEST_CASE("key_computation") {
    // Test that keys are different for different inputs
    unsigned long const key1 = memo_compute_key(1, 10);
    unsigned long const key2 = memo_compute_key(1, 20);
    unsigned long const key3 = memo_compute_key(2, 10);

    REQUIRE(key1 != key2);
    REQUIRE(key1 != key3);
    REQUIRE(key2 != key3);

    // Same inputs should produce same key
    unsigned long const key1_again = memo_compute_key(1, 10);
    REQUIRE(key1 == key1_again);
}

TEST_CASE("key_equality") {
    // Equal keys
    REQUIRE(memo_keys_equal(1, 10, 1, 10));
    REQUIRE(memo_keys_equal(0, 0, 0, 0));

    // Unequal keys
    REQUIRE(!memo_keys_equal(1, 10, 1, 20));
    REQUIRE(!memo_keys_equal(1, 10, 2, 10));
    REQUIRE(!memo_keys_equal(1, 10, 2, 20));
}


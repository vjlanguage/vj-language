/**
 * @file test_mem_compact.cpp
 * @brief Tests for memory compaction functionality
 */

#include <cstdio>
#include "doctest/doctest.h"
#include "vj/mem_compact.hpp"
#include "vj/mem_compact_view.hpp"

#include <cstring>
#include <cstdlib>


// ============================================================================
// Forwarding Table Tests
// ============================================================================

TEST_CASE("forwarding_create") {
    vj::ForwardingTableGuard table = vj::ForwardingTableGuard::create(16);
    REQUIRE(table);
    REQUIRE(table.view().count() == 0);
    REQUIRE(table.view().capacity() == 16);
}

TEST_CASE("forwarding_add_lookup") {
    VjForwardingTable* table = vj_forwarding_create(8);
    REQUIRE(table != nullptr);

    int obj1;
    int obj2;
    int obj3;
    int dest1;
    int dest2;
    int dest3;

    REQUIRE(vj_forwarding_add(table, &obj1, &dest1));
    REQUIRE(vj_forwarding_add(table, &obj2, &dest2));
    REQUIRE(vj_forwarding_add(table, &obj3, &dest3));
    
    REQUIRE(table->count == 3);
    
    REQUIRE(vj_forwarding_lookup(table, &obj1) == &dest1);
    REQUIRE(vj_forwarding_lookup(table, &obj2) == &dest2);
    REQUIRE(vj_forwarding_lookup(table, &obj3) == &dest3);
    
    int unknown;
    REQUIRE(vj_forwarding_lookup(table, &unknown) == nullptr);
    
    vj_forwarding_destroy(table);
}

TEST_CASE("forwarding_clear") {
    VjForwardingTable* table = vj_forwarding_create(8);
    REQUIRE(table != nullptr);

    int obj;
    int dest;
    vj_forwarding_add(table, &obj, &dest);
    REQUIRE(table->count == 1);
    
    vj_forwarding_clear(table);
    REQUIRE(table->count == 0);
    REQUIRE(vj_forwarding_lookup(table, &obj) == nullptr);
    
    vj_forwarding_destroy(table);
}

TEST_CASE("forwarding_grow") {
    VjForwardingTable* table = vj_forwarding_create(2);
    REQUIRE(table != nullptr);
    REQUIRE(table->capacity == 2);

    int objs[10];
    int dests[10];
    for (int i = 0; i < 10; i++) {
        REQUIRE(vj_forwarding_add(table, &objs[i], &dests[i]));
    }
    
    REQUIRE(table->count == 10);
    REQUIRE(table->capacity >= 10);
    
    for (int i = 0; i < 10; i++) {
        REQUIRE(vj_forwarding_lookup(table, &objs[i]) == &dests[i]);
    }
    
    vj_forwarding_destroy(table);
}

// ============================================================================
// Compactor Lifecycle Tests
// ============================================================================

TEST_CASE("compactor_create") {
    vj::CompactorGuard compactor = vj::CompactorGuard::create();
    REQUIRE(compactor);

    VjCompactConfig const cfg = vj_compactor_get_config(compactor.raw());
    REQUIRE(cfg.mode == VjCompactMode::VJ_COMPACT_INCREMENTAL);
    REQUIRE(cfg.strategy == VjCompactStrategy::VJ_COMPACT_STRATEGY_SLIDING);
    
}

TEST_CASE("compactor_create_with_config") {
    VjCompactConfig const cfg = {.mode = VjCompactMode::VJ_COMPACT_FULL,
                                 .strategy = VjCompactStrategy::VJ_COMPACT_STRATEGY_COPYING,
                                 .fragmentation_threshold = 0.25F,
                                 .min_free_space = static_cast<size_t>(1024) * 1024,
                                 .incremental_batch = 100,
                                 .enable_parallel = true,
                                 .update_remembered_set = false};

    VjCompactor* compactor = vj_compactor_create_with_config(&cfg);
    REQUIRE(compactor != nullptr);

    VjCompactConfig const result = vj_compactor_get_config(compactor);
    REQUIRE(result.mode == VjCompactMode::VJ_COMPACT_FULL);
    REQUIRE(result.strategy == VjCompactStrategy::VJ_COMPACT_STRATEGY_COPYING);
    REQUIRE(result.incremental_batch == 100);
    REQUIRE(result.enable_parallel);
    REQUIRE(!result.update_remembered_set);
    
    vj_compactor_destroy(compactor);
}

TEST_CASE("compactor_default_config") {
    VjCompactConfig const cfg = vj_compactor_default_config();

    REQUIRE(cfg.mode == VjCompactMode::VJ_COMPACT_INCREMENTAL);
    REQUIRE(cfg.strategy == VjCompactStrategy::VJ_COMPACT_STRATEGY_SLIDING);
    REQUIRE(cfg.fragmentation_threshold > 0);
    REQUIRE(cfg.min_free_space > 0);
    REQUIRE(cfg.incremental_batch > 0);
}

TEST_CASE("compactor_set_config") {
    VjCompactor* compactor = vj_compactor_create();
    REQUIRE(compactor != nullptr);

    VjCompactConfig const cfg = {.mode = VjCompactMode::VJ_COMPACT_NONE,
                                 .strategy = VjCompactStrategy::VJ_COMPACT_STRATEGY_LISP2,
                                 .fragmentation_threshold = 0.5F,
                                 .min_free_space = 2048,
                                 .incremental_batch = 50,
                                 .enable_parallel = false,
                                 .update_remembered_set = true};

    vj_compactor_set_config(compactor, &cfg);

    VjCompactConfig const result = vj_compactor_get_config(compactor);
    REQUIRE(result.mode == VjCompactMode::VJ_COMPACT_NONE);
    REQUIRE(result.strategy == VjCompactStrategy::VJ_COMPACT_STRATEGY_LISP2);
    REQUIRE(result.incremental_batch == 50);
    
    vj_compactor_destroy(compactor);
}

// ============================================================================
// Region Management Tests
// ============================================================================

TEST_CASE("compactor_add_region") {
    VjCompactor* compactor = vj_compactor_create();
    REQUIRE(compactor != nullptr);
    
    char buffer[1024];
    VjMemRegion region = {
        .start = buffer,
        .end = buffer + 1024,
        .free_ptr = buffer,
        .used = 0,
        .capacity = 1024,
        .is_compacting = false,
        .next = nullptr
    };
    
    vj_compactor_add_region(compactor, &region);

    float const frag = vj_compactor_fragmentation(compactor, nullptr);
    REQUIRE(frag >= 0.0F);

    vj_compactor_destroy(compactor);
}

TEST_CASE("compactor_remove_region") {
    VjCompactor* compactor = vj_compactor_create();
    REQUIRE(compactor != nullptr);
    
    char buffer[1024];
    VjMemRegion region = {
        .start = buffer,
        .end = buffer + 1024,
        .free_ptr = buffer,
        .used = 0,
        .capacity = 1024,
        .is_compacting = false,
        .next = nullptr
    };
    
    vj_compactor_add_region(compactor, &region);
    vj_compactor_remove_region(compactor, &region);

    float const frag = vj_compactor_fragmentation(compactor, nullptr);
    REQUIRE(frag == 0.0F);

    vj_compactor_destroy(compactor);
}

// ============================================================================
// Compaction Tests
// ============================================================================

TEST_CASE("compactor_should_compact_disabled") {
    VjCompactConfig cfg = vj_compactor_default_config();
    cfg.mode = VjCompactMode::VJ_COMPACT_NONE;
    
    VjCompactor* compactor = vj_compactor_create_with_config(&cfg);
    REQUIRE(compactor != nullptr);
    
    REQUIRE(!vj_compactor_should_compact(compactor, nullptr));
    
    vj_compactor_destroy(compactor);
}

TEST_CASE("compactor_incremental_no_regions") {
    VjCompactor* compactor = vj_compactor_create();
    REQUIRE(compactor != nullptr);

    bool const more = vj_compactor_compact_incremental(compactor, nullptr);
    REQUIRE(!more);
    
    const VjCompactStats* stats = vj_compactor_get_stats(compactor);
    REQUIRE(stats->total_compactions == 1);
    REQUIRE(stats->incremental_compactions == 1);
    
    vj_compactor_destroy(compactor);
}

TEST_CASE("compactor_full_no_regions") {
    VjCompactor* compactor = vj_compactor_create();
    REQUIRE(compactor != nullptr);

    bool const result = vj_compactor_compact_full(compactor, nullptr);
    REQUIRE(result);
    
    const VjCompactStats* stats = vj_compactor_get_stats(compactor);
    REQUIRE(stats->total_compactions == 1);
    REQUIRE(stats->full_compactions == 1);
    
    vj_compactor_destroy(compactor);
}

TEST_CASE("compactor_incremental_with_region") {
    VjCompactor* compactor = vj_compactor_create();
    REQUIRE(compactor != nullptr);
    
    char buffer[1024];
    VjMemRegion region = {
        .start = buffer,
        .end = buffer + 1024,
        .free_ptr = buffer + 512,
        .used = 256,
        .capacity = 1024,
        .is_compacting = false,
        .next = nullptr
    };
    
    vj_compactor_add_region(compactor, &region);
    
    // Run incremental compaction
    int iterations = 0;
    bool more = true;
    while (more && iterations < 100) {
        more = vj_compactor_compact_incremental(compactor, nullptr);
        iterations++;
    }
    
    // After compaction, free_ptr should be at used position
    REQUIRE(region.free_ptr == buffer + 256);
    
    vj_compactor_destroy(compactor);
}

TEST_CASE("compactor_full_with_region") {
    VjCompactor* compactor = vj_compactor_create();
    REQUIRE(compactor != nullptr);
    
    char buffer[2048];
    VjMemRegion region = {
        .start = buffer,
        .end = buffer + 2048,
        .free_ptr = buffer + 1500,
        .used = 1000,
        .capacity = 2048,
        .is_compacting = false,
        .next = nullptr
    };
    
    vj_compactor_add_region(compactor, &region);

    bool const result = vj_compactor_compact_full(compactor, nullptr);
    REQUIRE(result);
    
    REQUIRE(region.free_ptr == buffer + 1000);
    
    const VjCompactStats* stats = vj_compactor_get_stats(compactor);
    REQUIRE(stats->full_compactions == 1);
    
    vj_compactor_destroy(compactor);
}

TEST_CASE("compactor_emergency") {
    VjCompactor* compactor = vj_compactor_create();
    REQUIRE(compactor != nullptr);
    
    char buffer[4096];
    VjMemRegion region = {
        .start = buffer,
        .end = buffer + 4096,
        .free_ptr = buffer + 3000,
        .used = 1000,
        .capacity = 4096,
        .is_compacting = false,
        .next = nullptr
    };
    
    vj_compactor_add_region(compactor, &region);

    bool const result = vj_compactor_compact_emergency(compactor, nullptr, 2000);
    REQUIRE(result);
    
    const VjCompactStats* stats = vj_compactor_get_stats(compactor);
    REQUIRE(stats->emergency_compactions == 1);
    
    vj_compactor_destroy(compactor);
}

TEST_CASE("compactor_abort") {
    VjCompactor* compactor = vj_compactor_create();
    REQUIRE(compactor != nullptr);
    
    char buffer[1024];
    VjMemRegion region = {
        .start = buffer,
        .end = buffer + 1024,
        .free_ptr = buffer + 512,
        .used = 256,
        .capacity = 1024,
        .is_compacting = false,
        .next = nullptr
    };
    
    vj_compactor_add_region(compactor, &region);
    vj_compactor_compact_incremental(compactor, nullptr);
    vj_compactor_abort(compactor);
    
    REQUIRE(!vj_compactor_is_compacting(compactor));
    
    vj_compactor_destroy(compactor);
}

// ============================================================================
// Pointer Resolution Tests
// ============================================================================

TEST_CASE("compactor_resolve") {
    VjCompactor* compactor = vj_compactor_create();
    REQUIRE(compactor != nullptr);

    int old_obj;
    int new_obj;
    vj_compactor_forward(compactor, &old_obj, &new_obj);

    void const* resolved = vj_compactor_resolve(compactor, &old_obj);
    REQUIRE(resolved == &new_obj);
    
    int other;
    resolved = vj_compactor_resolve(compactor, &other);
    REQUIRE(resolved == &other);
    
    vj_compactor_destroy(compactor);
}

TEST_CASE("compactor_update_pointer") {
    VjCompactor* compactor = vj_compactor_create();
    REQUIRE(compactor != nullptr);

    int old_obj;
    int new_obj;
    int* ptr = &old_obj;
    
    vj_compactor_forward(compactor, &old_obj, &new_obj);
    vj_compactor_update_pointer(compactor, (void**)&ptr);
    
    REQUIRE(ptr == &new_obj);
    
    const VjCompactStats* stats = vj_compactor_get_stats(compactor);
    REQUIRE(stats->pointers_updated == 1);
    
    vj_compactor_destroy(compactor);
}

// ============================================================================
// Statistics Tests
// ============================================================================

TEST_CASE("compactor_stats") {
    VjCompactor* compactor = vj_compactor_create();
    REQUIRE(compactor != nullptr);
    
    const VjCompactStats* stats = vj_compactor_get_stats(compactor);
    REQUIRE(stats != nullptr);
    REQUIRE(stats->total_compactions == 0);
    
    vj_compactor_compact_full(compactor, nullptr);
    stats = vj_compactor_get_stats(compactor);
    REQUIRE(stats->total_compactions == 1);
    
    vj_compactor_destroy(compactor);
}

TEST_CASE("compactor_reset_stats") {
    VjCompactor* compactor = vj_compactor_create();
    REQUIRE(compactor != nullptr);
    
    vj_compactor_compact_full(compactor, nullptr);
    vj_compactor_reset_stats(compactor);
    
    const VjCompactStats* stats = vj_compactor_get_stats(compactor);
    REQUIRE(stats->total_compactions == 0);
    REQUIRE(stats->objects_moved == 0);
    
    vj_compactor_destroy(compactor);
}

// ============================================================================
// Verification Tests
// ============================================================================

TEST_CASE("compactor_verify_valid") {
    VjCompactor* compactor = vj_compactor_create();
    REQUIRE(compactor != nullptr);
    
    char buffer[1024];
    VjMemRegion region = {
        .start = buffer,
        .end = buffer + 1024,
        .free_ptr = buffer,
        .used = 0,
        .capacity = 1024,
        .is_compacting = false,
        .next = nullptr
    };
    
    vj_compactor_add_region(compactor, &region);
    REQUIRE(vj_compactor_verify(compactor));
    
    vj_compactor_destroy(compactor);
}

TEST_CASE("compactor_verify_null") {
    REQUIRE(!vj_compactor_verify(nullptr));
}


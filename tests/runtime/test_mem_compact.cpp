/**
 * @file test_mem_compact.cpp
 * @brief Tests for memory compaction functionality
 */

#include <cstdio>
#include "../test.h"
#include "vj/mem_compact.hpp"
#include "vj/mem_compact_view.hpp"

#include <cstring>
#include <cstdlib>


// ============================================================================
// Forwarding Table Tests
// ============================================================================

static void test_forwarding_create(void) {
    vj::ForwardingTableGuard table = vj::ForwardingTableGuard::create(16);
    TEST_ASSERT(table, "table should be created");
    TEST_ASSERT(table.view().count() == 0, "count should be 0");
    TEST_ASSERT(table.view().capacity() == 16, "capacity should be 16");
}

static void test_forwarding_add_lookup(void) {
    VjForwardingTable* table = vj_forwarding_create(8);
    TEST_ASSERT(table != nullptr, "table should be created");

    int obj1;
    int obj2;
    int obj3;
    int dest1;
    int dest2;
    int dest3;

    TEST_ASSERT(vj_forwarding_add(table, &obj1, &dest1), "add obj1");
    TEST_ASSERT(vj_forwarding_add(table, &obj2, &dest2), "add obj2");
    TEST_ASSERT(vj_forwarding_add(table, &obj3, &dest3), "add obj3");
    
    TEST_ASSERT(table->count == 3, "count should be 3");
    
    TEST_ASSERT(vj_forwarding_lookup(table, &obj1) == &dest1, "lookup obj1");
    TEST_ASSERT(vj_forwarding_lookup(table, &obj2) == &dest2, "lookup obj2");
    TEST_ASSERT(vj_forwarding_lookup(table, &obj3) == &dest3, "lookup obj3");
    
    int unknown;
    TEST_ASSERT(vj_forwarding_lookup(table, &unknown) == nullptr, "unknown returns nullptr");
    
    vj_forwarding_destroy(table);
}

static void test_forwarding_clear(void) {
    VjForwardingTable* table = vj_forwarding_create(8);
    TEST_ASSERT(table != nullptr, "table should be created");

    int obj;
    int dest;
    vj_forwarding_add(table, &obj, &dest);
    TEST_ASSERT(table->count == 1, "count should be 1");
    
    vj_forwarding_clear(table);
    TEST_ASSERT(table->count == 0, "count should be 0 after clear");
    TEST_ASSERT(vj_forwarding_lookup(table, &obj) == nullptr, "lookup after clear returns nullptr");
    
    vj_forwarding_destroy(table);
}

static void test_forwarding_grow(void) {
    VjForwardingTable* table = vj_forwarding_create(2);
    TEST_ASSERT(table != nullptr, "table should be created");
    TEST_ASSERT(table->capacity == 2, "initial capacity should be 2");

    int objs[10];
    int dests[10];
    for (int i = 0; i < 10; i++) {
        TEST_ASSERT(vj_forwarding_add(table, &objs[i], &dests[i]), "add should succeed");
    }
    
    TEST_ASSERT(table->count == 10, "count should be 10");
    TEST_ASSERT(table->capacity >= 10, "capacity should have grown");
    
    for (int i = 0; i < 10; i++) {
        TEST_ASSERT(vj_forwarding_lookup(table, &objs[i]) == &dests[i], "lookup after grow");
    }
    
    vj_forwarding_destroy(table);
}

// ============================================================================
// Compactor Lifecycle Tests
// ============================================================================

static void test_compactor_create(void) {
    vj::CompactorGuard compactor = vj::CompactorGuard::create();
    TEST_ASSERT(compactor, "compactor should be created");

    VjCompactConfig const cfg = vj_compactor_get_config(compactor.raw());
    TEST_ASSERT(cfg.mode == VjCompactMode::VJ_COMPACT_INCREMENTAL, "default mode incremental");
    TEST_ASSERT(cfg.strategy == VjCompactStrategy::VJ_COMPACT_STRATEGY_SLIDING, "default strategy sliding");
    
}

static void test_compactor_create_with_config(void) {
    VjCompactConfig const cfg = {.mode = VjCompactMode::VJ_COMPACT_FULL,
                                 .strategy = VjCompactStrategy::VJ_COMPACT_STRATEGY_COPYING,
                                 .fragmentation_threshold = 0.25F,
                                 .min_free_space = static_cast<size_t>(1024) * 1024,
                                 .incremental_batch = 100,
                                 .enable_parallel = true,
                                 .update_remembered_set = false};

    VjCompactor* compactor = vj_compactor_create_with_config(&cfg);
    TEST_ASSERT(compactor != nullptr, "compactor should be created");

    VjCompactConfig const result = vj_compactor_get_config(compactor);
    TEST_ASSERT(result.mode == VjCompactMode::VJ_COMPACT_FULL, "mode full");
    TEST_ASSERT(result.strategy == VjCompactStrategy::VJ_COMPACT_STRATEGY_COPYING, "strategy copying");
    TEST_ASSERT(result.incremental_batch == 100, "batch 100");
    TEST_ASSERT(result.enable_parallel, "parallel enabled");
    TEST_ASSERT(!result.update_remembered_set, "remembered set disabled");
    
    vj_compactor_destroy(compactor);
}

static void test_compactor_default_config(void) {
    VjCompactConfig const cfg = vj_compactor_default_config();

    TEST_ASSERT(cfg.mode == VjCompactMode::VJ_COMPACT_INCREMENTAL, "default mode");
    TEST_ASSERT(cfg.strategy == VjCompactStrategy::VJ_COMPACT_STRATEGY_SLIDING, "default strategy");
    TEST_ASSERT(cfg.fragmentation_threshold > 0, "threshold positive");
    TEST_ASSERT(cfg.min_free_space > 0, "min free positive");
    TEST_ASSERT(cfg.incremental_batch > 0, "batch positive");
}

static void test_compactor_set_config(void) {
    VjCompactor* compactor = vj_compactor_create();
    TEST_ASSERT(compactor != nullptr, "compactor should be created");

    VjCompactConfig const cfg = {.mode = VjCompactMode::VJ_COMPACT_NONE,
                                 .strategy = VjCompactStrategy::VJ_COMPACT_STRATEGY_LISP2,
                                 .fragmentation_threshold = 0.5F,
                                 .min_free_space = 2048,
                                 .incremental_batch = 50,
                                 .enable_parallel = false,
                                 .update_remembered_set = true};

    vj_compactor_set_config(compactor, &cfg);

    VjCompactConfig const result = vj_compactor_get_config(compactor);
    TEST_ASSERT(result.mode == VjCompactMode::VJ_COMPACT_NONE, "mode none");
    TEST_ASSERT(result.strategy == VjCompactStrategy::VJ_COMPACT_STRATEGY_LISP2, "strategy lisp2");
    TEST_ASSERT(result.incremental_batch == 50, "batch 50");
    
    vj_compactor_destroy(compactor);
}

// ============================================================================
// Region Management Tests
// ============================================================================

static void test_compactor_add_region(void) {
    VjCompactor* compactor = vj_compactor_create();
    TEST_ASSERT(compactor != nullptr, "compactor should be created");
    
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
    TEST_ASSERT(frag >= 0.0F, "fragmentation non-negative");

    vj_compactor_destroy(compactor);
}

static void test_compactor_remove_region(void) {
    VjCompactor* compactor = vj_compactor_create();
    TEST_ASSERT(compactor != nullptr, "compactor should be created");
    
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
    TEST_ASSERT(frag == 0.0F, "fragmentation 0 after remove");

    vj_compactor_destroy(compactor);
}

// ============================================================================
// Compaction Tests
// ============================================================================

static void test_compactor_should_compact_disabled(void) {
    VjCompactConfig cfg = vj_compactor_default_config();
    cfg.mode = VjCompactMode::VJ_COMPACT_NONE;
    
    VjCompactor* compactor = vj_compactor_create_with_config(&cfg);
    TEST_ASSERT(compactor != nullptr, "compactor should be created");
    
    TEST_ASSERT(!vj_compactor_should_compact(compactor, nullptr), "should not compact when disabled");
    
    vj_compactor_destroy(compactor);
}

static void test_compactor_incremental_no_regions(void) {
    VjCompactor* compactor = vj_compactor_create();
    TEST_ASSERT(compactor != nullptr, "compactor should be created");

    bool const more = vj_compactor_compact_incremental(compactor, nullptr);
    TEST_ASSERT(!more, "should complete immediately");
    
    const VjCompactStats* stats = vj_compactor_get_stats(compactor);
    TEST_ASSERT(stats->total_compactions == 1, "total compactions 1");
    TEST_ASSERT(stats->incremental_compactions == 1, "incremental compactions 1");
    
    vj_compactor_destroy(compactor);
}

static void test_compactor_full_no_regions(void) {
    VjCompactor* compactor = vj_compactor_create();
    TEST_ASSERT(compactor != nullptr, "compactor should be created");

    bool const result = vj_compactor_compact_full(compactor, nullptr);
    TEST_ASSERT(result, "full compact should succeed");
    
    const VjCompactStats* stats = vj_compactor_get_stats(compactor);
    TEST_ASSERT(stats->total_compactions == 1, "total compactions 1");
    TEST_ASSERT(stats->full_compactions == 1, "full compactions 1");
    
    vj_compactor_destroy(compactor);
}

static void test_compactor_incremental_with_region(void) {
    VjCompactor* compactor = vj_compactor_create();
    TEST_ASSERT(compactor != nullptr, "compactor should be created");
    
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
    TEST_ASSERT(region.free_ptr == buffer + 256, "free_ptr at used position");
    
    vj_compactor_destroy(compactor);
}

static void test_compactor_full_with_region(void) {
    VjCompactor* compactor = vj_compactor_create();
    TEST_ASSERT(compactor != nullptr, "compactor should be created");
    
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
    TEST_ASSERT(result, "full compact should succeed");
    
    TEST_ASSERT(region.free_ptr == buffer + 1000, "free_ptr compacted");
    
    const VjCompactStats* stats = vj_compactor_get_stats(compactor);
    TEST_ASSERT(stats->full_compactions == 1, "full compactions 1");
    
    vj_compactor_destroy(compactor);
}

static void test_compactor_emergency(void) {
    VjCompactor* compactor = vj_compactor_create();
    TEST_ASSERT(compactor != nullptr, "compactor should be created");
    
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
    TEST_ASSERT(result, "emergency compact should succeed");
    
    const VjCompactStats* stats = vj_compactor_get_stats(compactor);
    TEST_ASSERT(stats->emergency_compactions == 1, "emergency compactions 1");
    
    vj_compactor_destroy(compactor);
}

static void test_compactor_abort(void) {
    VjCompactor* compactor = vj_compactor_create();
    TEST_ASSERT(compactor != nullptr, "compactor should be created");
    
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
    
    TEST_ASSERT(!vj_compactor_is_compacting(compactor), "not compacting after abort");
    
    vj_compactor_destroy(compactor);
}

// ============================================================================
// Pointer Resolution Tests
// ============================================================================

static void test_compactor_resolve(void) {
    VjCompactor* compactor = vj_compactor_create();
    TEST_ASSERT(compactor != nullptr, "compactor should be created");

    int old_obj;
    int new_obj;
    vj_compactor_forward(compactor, &old_obj, &new_obj);

    void const* resolved = vj_compactor_resolve(compactor, &old_obj);
    TEST_ASSERT(resolved == &new_obj, "should resolve to new address");
    
    int other;
    resolved = vj_compactor_resolve(compactor, &other);
    TEST_ASSERT(resolved == &other, "non-forwarded returns original");
    
    vj_compactor_destroy(compactor);
}

static void test_compactor_update_pointer(void) {
    VjCompactor* compactor = vj_compactor_create();
    TEST_ASSERT(compactor != nullptr, "compactor should be created");

    int old_obj;
    int new_obj;
    int* ptr = &old_obj;
    
    vj_compactor_forward(compactor, &old_obj, &new_obj);
    vj_compactor_update_pointer(compactor, (void**)&ptr);
    
    TEST_ASSERT(ptr == &new_obj, "pointer should be updated");
    
    const VjCompactStats* stats = vj_compactor_get_stats(compactor);
    TEST_ASSERT(stats->pointers_updated == 1, "pointers_updated 1");
    
    vj_compactor_destroy(compactor);
}

// ============================================================================
// Statistics Tests
// ============================================================================

static void test_compactor_stats(void) {
    VjCompactor* compactor = vj_compactor_create();
    TEST_ASSERT(compactor != nullptr, "compactor should be created");
    
    const VjCompactStats* stats = vj_compactor_get_stats(compactor);
    TEST_ASSERT(stats != nullptr, "stats not null");
    TEST_ASSERT(stats->total_compactions == 0, "initial total 0");
    
    vj_compactor_compact_full(compactor, nullptr);
    stats = vj_compactor_get_stats(compactor);
    TEST_ASSERT(stats->total_compactions == 1, "total 1 after compact");
    
    vj_compactor_destroy(compactor);
}

static void test_compactor_reset_stats(void) {
    VjCompactor* compactor = vj_compactor_create();
    TEST_ASSERT(compactor != nullptr, "compactor should be created");
    
    vj_compactor_compact_full(compactor, nullptr);
    vj_compactor_reset_stats(compactor);
    
    const VjCompactStats* stats = vj_compactor_get_stats(compactor);
    TEST_ASSERT(stats->total_compactions == 0, "total 0 after reset");
    TEST_ASSERT(stats->objects_moved == 0, "objects_moved 0 after reset");
    
    vj_compactor_destroy(compactor);
}

// ============================================================================
// Verification Tests
// ============================================================================

static void test_compactor_verify_valid(void) {
    VjCompactor* compactor = vj_compactor_create();
    TEST_ASSERT(compactor != nullptr, "compactor should be created");
    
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
    TEST_ASSERT(vj_compactor_verify(compactor), "verify should pass");
    
    vj_compactor_destroy(compactor);
}

static void test_compactor_verify_null(void) {
    TEST_ASSERT(!vj_compactor_verify(nullptr), "verify null should fail");
}

// ============================================================================
// Main
// ============================================================================

static void run_forwarding_tests(void) {
    TEST_RUN(test_forwarding_create);
    TEST_RUN(test_forwarding_add_lookup);
    TEST_RUN(test_forwarding_clear);
    TEST_RUN(test_forwarding_grow);
}

static void run_compactor_lifecycle_tests(void) {
    TEST_RUN(test_compactor_create);
    TEST_RUN(test_compactor_create_with_config);
    TEST_RUN(test_compactor_default_config);
    TEST_RUN(test_compactor_set_config);
}

static void run_region_tests(void) {
    TEST_RUN(test_compactor_add_region);
    TEST_RUN(test_compactor_remove_region);
}

static void run_compaction_tests(void) {
    TEST_RUN(test_compactor_should_compact_disabled);
    TEST_RUN(test_compactor_incremental_no_regions);
    TEST_RUN(test_compactor_full_no_regions);
    TEST_RUN(test_compactor_incremental_with_region);
    TEST_RUN(test_compactor_full_with_region);
    TEST_RUN(test_compactor_emergency);
    TEST_RUN(test_compactor_abort);
}

static void run_pointer_resolution_tests(void) {
    TEST_RUN(test_compactor_resolve);
    TEST_RUN(test_compactor_update_pointer);
}

static void run_compactor_statistics_tests(void) {
    TEST_RUN(test_compactor_stats);
    TEST_RUN(test_compactor_reset_stats);
}

static void run_compactor_verification_tests(void) {
    TEST_RUN(test_compactor_verify_valid);
    TEST_RUN(test_compactor_verify_null);
}

int main(void) {
    printf("\n=== Memory Compaction Tests ===\n\n");
    TEST_BEGIN();
    run_forwarding_tests();
    run_compactor_lifecycle_tests();
    run_region_tests();
    run_compaction_tests();
    run_pointer_resolution_tests();
    run_compactor_statistics_tests();
    run_compactor_verification_tests();
    TEST_END();
}

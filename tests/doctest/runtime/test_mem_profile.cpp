/**
 * @file test_mem_profile.cpp
 * @brief Tests for memory profiling module
 */

// These assertions validate runtime profiler state and must remain runtime
// checks; clang-tidy's static-assert suggestion is not applicable here.
// NOLINTBEGIN(misc-static-assert)
// NOLINTBEGIN(readability-function-size)
// The profiler test also exercises the private diagnostics event bridge through
// its test-facing implementation header.
// NOLINTBEGIN(misc-include-cleaner)

#include "doctest/doctest.h"

#include "vj/mem_profile.hpp"
#include "vj/mem_profile_view.hpp"
#include "debug/diagnostics_profile_events.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>


// ============================================================================
// Profiler Lifecycle Tests
// ============================================================================

TEST_CASE("profiler_create") {
    vj::MemProfilerGuard profiler = vj::MemProfilerGuard::create();
    REQUIRE(profiler);
    REQUIRE(profiler.view().enabled());
    REQUIRE(!profiler.view().paused());
}

TEST_CASE("profiler_create_with_config") {
    VjProfileConfig const config = {
        .track_sites = true,
        .track_timeline = false,
        .track_sizes = true,
        .track_leaks = false,
        .timeline_capacity = 1000,
        .tracker_buckets = 256,
    };

    vj::MemProfilerGuard profiler = vj::MemProfilerGuard::create(config);
    REQUIRE(profiler);
    REQUIRE(profiler.view().config().tracks_sites());
    REQUIRE(!profiler.view().config().tracks_timeline());
}

TEST_CASE("profiler_enable_disable") {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    REQUIRE(profiler->enabled == true);
    
    vj_mem_profiler_disable(profiler);
    REQUIRE(profiler->enabled == false);
    
    vj_mem_profiler_enable(profiler);
    REQUIRE(profiler->enabled == true);
    
    vj_mem_profiler_destroy(profiler);
}

TEST_CASE("profiler_pause_resume") {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    REQUIRE(profiler->paused == false);
    
    vj_mem_profiler_pause(profiler);
    REQUIRE(profiler->paused == true);
    
    vj_mem_profiler_resume(profiler);
    REQUIRE(profiler->paused == false);
    
    vj_mem_profiler_destroy(profiler);
}

TEST_CASE("profiler_reset") {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    // Record some events
    void* ptr = malloc(100);
    vj_mem_profiler_alloc(profiler, ptr, 100, "test.c", 10, "test");
    vj_mem_profiler_free(profiler, ptr);
    free(ptr);
    
    REQUIRE(profiler->stats.total_allocs == 1);
    
    // Reset
    vj_mem_profiler_reset(profiler);
    
    REQUIRE(profiler->stats.total_allocs == 0);
    REQUIRE(profiler->stats.current_bytes == 0);
    
    vj_mem_profiler_destroy(profiler);
}

// ============================================================================
// Event Recording Tests
// ============================================================================

TEST_CASE("alloc_event") {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    void* ptr = malloc(100);
    vj_mem_profiler_alloc(profiler, ptr, 100, "test.c", 10, "test_func");
    
    REQUIRE(profiler->stats.total_allocs == 1);
    REQUIRE(profiler->stats.current_allocs == 1);
    REQUIRE(profiler->stats.total_bytes == 100);
    REQUIRE(profiler->stats.current_bytes == 100);
    
    vj_mem_profiler_free(profiler, ptr);
    free(ptr);
    
    vj_mem_profiler_destroy(profiler);
}

TEST_CASE("free_event") {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    void* ptr = malloc(100);
    vj_mem_profiler_alloc(profiler, ptr, 100, "test.c", 10, "test_func");
    vj_mem_profiler_free(profiler, ptr);
    free(ptr);
    
    REQUIRE(profiler->stats.total_frees == 1);
    REQUIRE(profiler->stats.current_allocs == 0);
    REQUIRE(profiler->stats.current_bytes == 0);
    REQUIRE(profiler->stats.freed_bytes == 100);
    
    vj_mem_profiler_destroy(profiler);
}

TEST_CASE("multiple_allocs") {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    void* ptrs[5];
    for (int i = 0; i < 5; i++) {
        ptrs[i] = malloc(100);
        vj_mem_profiler_alloc(profiler, ptrs[i], 100, "test.c", i, "test");
    }
    
    REQUIRE(profiler->stats.total_allocs == 5);
    REQUIRE(profiler->stats.current_allocs == 5);
    REQUIRE(profiler->stats.current_bytes == 500);
    
    for (int i = 0; i < 5; i++) {
        vj_mem_profiler_free(profiler, ptrs[i]);
        free(ptrs[i]);
    }
    
    REQUIRE(profiler->stats.current_allocs == 0);
    
    vj_mem_profiler_destroy(profiler);
}

TEST_CASE("peak_tracking") {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    void* ptr1 = malloc(100);
    vj_mem_profiler_alloc(profiler, ptr1, 100, "test.c", 1, "test");
    
    void* ptr2 = malloc(200);
    vj_mem_profiler_alloc(profiler, ptr2, 200, "test.c", 2, "test");
    
    // Peak should be 300
    REQUIRE(profiler->stats.peak_bytes == 300);
    
    vj_mem_profiler_free(profiler, ptr1);
    free(ptr1);
    
    // Peak should still be 300
    REQUIRE(profiler->stats.peak_bytes == 300);
    REQUIRE(profiler->stats.current_bytes == 200);
    
    vj_mem_profiler_free(profiler, ptr2);
    free(ptr2);
    
    vj_mem_profiler_destroy(profiler);
}

TEST_CASE("gc_events") {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    vj_mem_profiler_gc_start(profiler);
    vj_mem_profiler_gc_end(profiler, 1000);
    
    REQUIRE(profiler->stats.gc_cycles == 1);
    REQUIRE(profiler->stats.gc_freed_bytes == 1000);
    
    vj_mem_profiler_gc_start(profiler);
    vj_mem_profiler_gc_end(profiler, 500);
    
    REQUIRE(profiler->stats.gc_cycles == 2);
    REQUIRE(profiler->stats.gc_freed_bytes == 1500);
    
    vj_mem_profiler_destroy(profiler);
}

static int g_memory_event_count = 0;
static uint32_t g_memory_event_kinds[8] = {};
static uint64_t g_memory_event_bytes[8] = {};
static uint64_t g_memory_source_id = 0;
static bool g_memory_event_valid = true;

static VjDiagnosticsResult on_memory_event(uint64_t listener_id,
                                           const VjDiagnosticsProfileEvent* event) {
    if (listener_id != 74 || !event || event->source_id == 0 ||
        g_memory_event_count >= 8) {
        g_memory_event_valid = false;
        return VJ_DIAGNOSTICS_INVALID_STATE;
    }
    g_memory_event_kinds[g_memory_event_count++] = event->kind;
    g_memory_event_bytes[g_memory_event_count - 1] = event->bytes;
    if (g_memory_source_id == 0) g_memory_source_id = event->source_id;
    if (event->source_id != g_memory_source_id) {
        g_memory_event_valid = false;
        return VJ_DIAGNOSTICS_INVALID_STATE;
    }
    return VJ_DIAGNOSTICS_OK;
}

TEST_CASE("memory_profiler_event_sink") {
    VjDiagnosticsProfileEventSink sink = {};
    sink.struct_size = sizeof(sink);
    sink.listener_id = 74;
    sink.callback = on_memory_event;
    REQUIRE(vj_diagnostics_set_profile_event_sink(&sink) == VJ_DIAGNOSTICS_OK);

    g_memory_event_count = 0;
    g_memory_source_id = 0;
    g_memory_event_valid = true;
    memset(g_memory_event_bytes, 0, sizeof(g_memory_event_bytes));
    VjMemProfiler* profiler = vj_mem_profiler_create();
    void* ptr = malloc(32);
    vj_mem_profiler_alloc(profiler, ptr, 32, "event.c", 7, "allocEvent");
    vj_mem_profiler_free(profiler, ptr);
    vj_mem_profiler_gc_start(profiler);
    vj_mem_profiler_gc_end(profiler, 16);
    REQUIRE(g_memory_event_count == 4);
    REQUIRE(g_memory_event_valid);
    REQUIRE(g_memory_event_kinds[0] == VJ_DIAGNOSTICS_PROFILE_MEMORY_ALLOC);
    REQUIRE(g_memory_event_kinds[1] == VJ_DIAGNOSTICS_PROFILE_MEMORY_FREE);
    REQUIRE(g_memory_event_kinds[2] == VJ_DIAGNOSTICS_PROFILE_GC_START);
    REQUIRE(g_memory_event_kinds[3] == VJ_DIAGNOSTICS_PROFILE_GC_END);
    REQUIRE(g_memory_event_bytes[0] == 32);
    REQUIRE(g_memory_event_bytes[1] == 32);
    REQUIRE(g_memory_event_bytes[3] == 16);
    vj_diagnostics_set_profile_event_sink(nullptr);
    vj_mem_profiler_gc_start(profiler);
    REQUIRE(g_memory_event_count == 4);
    free(ptr);
    vj_mem_profiler_destroy(profiler);
}

TEST_CASE("disabled_profiling") {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    vj_mem_profiler_disable(profiler);
    
    void* ptr = malloc(100);
    vj_mem_profiler_alloc(profiler, ptr, 100, "test.c", 1, "test");
    
    // Should not record when disabled
    REQUIRE(profiler->stats.total_allocs == 0);
    
    free(ptr);
    vj_mem_profiler_destroy(profiler);
}

TEST_CASE("paused_profiling") {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    vj_mem_profiler_pause(profiler);
    
    void* ptr = malloc(100);
    vj_mem_profiler_alloc(profiler, ptr, 100, "test.c", 1, "test");
    
    // Should not record when paused
    REQUIRE(profiler->stats.total_allocs == 0);
    
    vj_mem_profiler_resume(profiler);
    
    void* ptr2 = malloc(200);
    vj_mem_profiler_alloc(profiler, ptr2, 200, "test.c", 2, "test");
    
    REQUIRE(profiler->stats.total_allocs == 1);
    
    free(ptr);
    free(ptr2);
    vj_mem_profiler_destroy(profiler);
}

// ============================================================================
// Site Tracking Tests
// ============================================================================

TEST_CASE("site_tracking") {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    void* ptr1 = malloc(100);
    vj_mem_profiler_alloc(profiler, ptr1, 100, "a.c", 10, "func_a");
    
    void* ptr2 = malloc(200);
    vj_mem_profiler_alloc(profiler, ptr2, 200, "b.c", 20, "func_b");
    
    void* ptr3 = malloc(150);
    vj_mem_profiler_alloc(profiler, ptr3, 150, "a.c", 10, "func_a");
    
    REQUIRE(profiler->site_count == 2);
    
    size_t count;
    const VjAllocSiteStats* sites = vj_mem_profiler_sites(profiler, &count);
    REQUIRE(count == 2);
    REQUIRE(sites != nullptr);
    
    vj_mem_profiler_free(profiler, ptr1);
    vj_mem_profiler_free(profiler, ptr2);
    vj_mem_profiler_free(profiler, ptr3);
    
    free(ptr1);
    free(ptr2);
    free(ptr3);
    vj_mem_profiler_destroy(profiler);
}

TEST_CASE("top_sites") {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    // Site A: 300 bytes
    void* a1 = malloc(100);
    vj_mem_profiler_alloc(profiler, a1, 100, "a.c", 1, "a");
    void* a2 = malloc(200);
    vj_mem_profiler_alloc(profiler, a2, 200, "a.c", 1, "a");
    
    // Site B: 500 bytes
    void* b1 = malloc(500);
    vj_mem_profiler_alloc(profiler, b1, 500, "b.c", 1, "b");
    
    // Site C: 100 bytes
    void* c1 = malloc(100);
    vj_mem_profiler_alloc(profiler, c1, 100, "c.c", 1, "c");
    
    VjAllocSiteStats top[3];
    size_t const count = vj_mem_profiler_top_sites_by_bytes(profiler, 3, top);

    REQUIRE(count == 3);
    REQUIRE(top[0].current_bytes == 500);  // Site B
    REQUIRE(top[1].current_bytes == 300);  // Site A
    REQUIRE(top[2].current_bytes == 100);  // Site C
    
    free(a1);
    free(a2);
    free(b1);
    free(c1);
    vj_mem_profiler_destroy(profiler);
}

// ============================================================================
// Histogram Tests
// ============================================================================

TEST_CASE("histogram") {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    // Allocate various sizes
    void* ptr1 = malloc(16);
    vj_mem_profiler_alloc(profiler, ptr1, 16, "test.c", 1, "t");
    
    void* ptr2 = malloc(100);
    vj_mem_profiler_alloc(profiler, ptr2, 100, "test.c", 2, "t");
    
    void* ptr3 = malloc(1000);
    vj_mem_profiler_alloc(profiler, ptr3, 1000, "test.c", 3, "t");
    
    const VjSizeHistogram* hist = vj_mem_profiler_histogram(profiler);
    REQUIRE(hist != nullptr);
    
    // Check that buckets have counts
    size_t total_count = 0;
    for (size_t i = 0; i < VJ_PROFILE_SIZE_BUCKETS; i++) {
        total_count += hist->buckets[i];
    }
    REQUIRE(total_count == 3);
    
    free(ptr1);
    free(ptr2);
    free(ptr3);
    vj_mem_profiler_destroy(profiler);
}

// ============================================================================
// Timeline Tests
// ============================================================================

TEST_CASE("timeline") {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    void* ptr = malloc(100);
    vj_mem_profiler_alloc(profiler, ptr, 100, "test.c", 1, "t");
    vj_mem_profiler_free(profiler, ptr);
    free(ptr);
    
    const VjMemTimeline* timeline = vj_mem_profiler_timeline(profiler);
    REQUIRE(timeline != nullptr);
    REQUIRE(timeline->count == 2);  // alloc + free
    
    vj_mem_profiler_destroy(profiler);
}

// ============================================================================
// Analysis Tests
// ============================================================================

TEST_CASE("fragmentation") {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    // Create some fragmentation
    void* ptrs[10];
    for (int i = 0; i < 10; i++) {
        ptrs[i] = malloc(100);
        vj_mem_profiler_alloc(profiler, ptrs[i], 100, "t.c", i, "t");
    }
    
    // Free every other
    for (int i = 0; i < 10; i += 2) {
        vj_mem_profiler_free(profiler, ptrs[i]);
        free(ptrs[i]);
    }

    double const frag = vj_mem_profiler_fragmentation(profiler);
    // Should show some fragmentation (using 50% of peak)
    REQUIRE(static_cast<bool>(frag >= 0.0 && frag <= 1.0)); // NOLINT(readability-simplify-boolean-expr): the range assertion intentionally checks both bounds.
    REQUIRE(frag > 0.4);  // ~50% fragmentation expected
    
    for (int i = 1; i < 10; i += 2) {
        free(ptrs[i]);
    }
    vj_mem_profiler_destroy(profiler);
}

TEST_CASE("bytes_by_type") {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    void* ptr1 = malloc(100);
    vj_mem_profiler_alloc(profiler, ptr1, 100, "t.c", 1, "create_string");
    
    void* ptr2 = malloc(200);
    vj_mem_profiler_alloc(profiler, ptr2, 200, "t.c", 2, "create_array");
    
    void* ptr3 = malloc(150);
    vj_mem_profiler_alloc(profiler, ptr3, 150, "t.c", 3, "create_string_buffer");

    size_t const string_bytes = vj_mem_profiler_bytes_by_type(profiler, "string");
    REQUIRE(string_bytes == 250);  // 100 + 150

    size_t const array_bytes = vj_mem_profiler_bytes_by_type(profiler, "array");
    REQUIRE(array_bytes == 200);
    
    free(ptr1);
    free(ptr2);
    free(ptr3);
    vj_mem_profiler_destroy(profiler);
}

// ============================================================================
// Reporting Tests
// ============================================================================

TEST_CASE("report_text") {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    void* ptr = malloc(100);
    vj_mem_profiler_alloc(profiler, ptr, 100, "test.c", 1, "test");
    
    char buffer[1024];
    size_t const len = vj_mem_profiler_report(profiler, VJ_REPORT_TEXT, buffer, sizeof(buffer));

    REQUIRE(len > 0);
    REQUIRE(strstr(buffer, "Memory Profile") != nullptr);
    
    free(ptr);
    vj_mem_profiler_destroy(profiler);
}

TEST_CASE("report_json") {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    void* ptr = malloc(100);
    vj_mem_profiler_alloc(profiler, ptr, 100, "test.c", 1, "test");
    
    char buffer[1024];
    size_t const len = vj_mem_profiler_report(profiler, VJ_REPORT_JSON, buffer, sizeof(buffer));

    REQUIRE(len > 0);
    REQUIRE(buffer[0] == '{');
    REQUIRE(strstr(buffer, "total_allocs") != nullptr);
    
    free(ptr);
    vj_mem_profiler_destroy(profiler);
}

TEST_CASE("report_csv") {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    void* ptr = malloc(100);
    vj_mem_profiler_alloc(profiler, ptr, 100, "test.c", 1, "test");
    
    char buffer[1024];
    size_t const len = vj_mem_profiler_report(profiler, VJ_REPORT_CSV, buffer, sizeof(buffer));

    REQUIRE(len > 0);
    REQUIRE(strstr(buffer, "metric,value") != nullptr);
    
    free(ptr);
    vj_mem_profiler_destroy(profiler);
}

// ============================================================================
// Default Profiler Tests
// ============================================================================

TEST_CASE("default_profiler") {
    REQUIRE(vj_default_profiler == nullptr);
    
    VJ_PROFILE_INIT();
    REQUIRE(vj_default_profiler != nullptr);
    
    void* ptr = malloc(100);
    VJ_MEM_PROFILE_ALLOC(ptr, 100);
    VJ_MEM_PROFILE_FREE(ptr);
    free(ptr);
    
    REQUIRE(vj_default_profiler->stats.total_allocs == 1);
    
    vj_mem_profiler_destroy(vj_default_profiler);
    vj_default_profiler = nullptr;
}


// NOLINTEND(misc-include-cleaner)
// NOLINTEND(readability-function-size)
// NOLINTEND(misc-static-assert)

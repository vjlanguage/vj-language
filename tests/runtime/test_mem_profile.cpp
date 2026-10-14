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

#include "vj/mem_profile.hpp"
#include "vj/mem_profile_view.hpp"
#include "debug/diagnostics_profile_events.hpp"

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
    if (!(cond)) { \
        printf("FAILED at %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        assert(0); \
    } \
} while(0)

// ============================================================================
// Profiler Lifecycle Tests
// ============================================================================

static void test_profiler_create(void) {
    vj::MemProfilerGuard profiler = vj::MemProfilerGuard::create();
    TEST_ASSERT(profiler);
    TEST_ASSERT(profiler.view().enabled());
    TEST_ASSERT(!profiler.view().paused());
}

static void test_profiler_create_with_config(void) {
    VjProfileConfig const config = {
        .track_sites = true,
        .track_timeline = false,
        .track_sizes = true,
        .track_leaks = false,
        .timeline_capacity = 1000,
        .tracker_buckets = 256,
    };

    vj::MemProfilerGuard profiler = vj::MemProfilerGuard::create(config);
    TEST_ASSERT(profiler);
    TEST_ASSERT(profiler.view().config().tracks_sites());
    TEST_ASSERT(!profiler.view().config().tracks_timeline());
}

static void test_profiler_enable_disable(void) {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    TEST_ASSERT(profiler->enabled == true);
    
    vj_mem_profiler_disable(profiler);
    TEST_ASSERT(profiler->enabled == false);
    
    vj_mem_profiler_enable(profiler);
    TEST_ASSERT(profiler->enabled == true);
    
    vj_mem_profiler_destroy(profiler);
}

static void test_profiler_pause_resume(void) {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    TEST_ASSERT(profiler->paused == false);
    
    vj_mem_profiler_pause(profiler);
    TEST_ASSERT(profiler->paused == true);
    
    vj_mem_profiler_resume(profiler);
    TEST_ASSERT(profiler->paused == false);
    
    vj_mem_profiler_destroy(profiler);
}

static void test_profiler_reset(void) {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    // Record some events
    void* ptr = malloc(100);
    vj_mem_profiler_alloc(profiler, ptr, 100, "test.c", 10, "test");
    vj_mem_profiler_free(profiler, ptr);
    free(ptr);
    
    TEST_ASSERT(profiler->stats.total_allocs == 1);
    
    // Reset
    vj_mem_profiler_reset(profiler);
    
    TEST_ASSERT(profiler->stats.total_allocs == 0);
    TEST_ASSERT(profiler->stats.current_bytes == 0);
    
    vj_mem_profiler_destroy(profiler);
}

// ============================================================================
// Event Recording Tests
// ============================================================================

static void test_alloc_event(void) {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    void* ptr = malloc(100);
    vj_mem_profiler_alloc(profiler, ptr, 100, "test.c", 10, "test_func");
    
    TEST_ASSERT(profiler->stats.total_allocs == 1);
    TEST_ASSERT(profiler->stats.current_allocs == 1);
    TEST_ASSERT(profiler->stats.total_bytes == 100);
    TEST_ASSERT(profiler->stats.current_bytes == 100);
    
    vj_mem_profiler_free(profiler, ptr);
    free(ptr);
    
    vj_mem_profiler_destroy(profiler);
}

static void test_free_event(void) {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    void* ptr = malloc(100);
    vj_mem_profiler_alloc(profiler, ptr, 100, "test.c", 10, "test_func");
    vj_mem_profiler_free(profiler, ptr);
    free(ptr);
    
    TEST_ASSERT(profiler->stats.total_frees == 1);
    TEST_ASSERT(profiler->stats.current_allocs == 0);
    TEST_ASSERT(profiler->stats.current_bytes == 0);
    TEST_ASSERT(profiler->stats.freed_bytes == 100);
    
    vj_mem_profiler_destroy(profiler);
}

static void test_multiple_allocs(void) {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    void* ptrs[5];
    for (int i = 0; i < 5; i++) {
        ptrs[i] = malloc(100);
        vj_mem_profiler_alloc(profiler, ptrs[i], 100, "test.c", i, "test");
    }
    
    TEST_ASSERT(profiler->stats.total_allocs == 5);
    TEST_ASSERT(profiler->stats.current_allocs == 5);
    TEST_ASSERT(profiler->stats.current_bytes == 500);
    
    for (int i = 0; i < 5; i++) {
        vj_mem_profiler_free(profiler, ptrs[i]);
        free(ptrs[i]);
    }
    
    TEST_ASSERT(profiler->stats.current_allocs == 0);
    
    vj_mem_profiler_destroy(profiler);
}

static void test_peak_tracking(void) {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    void* ptr1 = malloc(100);
    vj_mem_profiler_alloc(profiler, ptr1, 100, "test.c", 1, "test");
    
    void* ptr2 = malloc(200);
    vj_mem_profiler_alloc(profiler, ptr2, 200, "test.c", 2, "test");
    
    // Peak should be 300
    TEST_ASSERT(profiler->stats.peak_bytes == 300);
    
    vj_mem_profiler_free(profiler, ptr1);
    free(ptr1);
    
    // Peak should still be 300
    TEST_ASSERT(profiler->stats.peak_bytes == 300);
    TEST_ASSERT(profiler->stats.current_bytes == 200);
    
    vj_mem_profiler_free(profiler, ptr2);
    free(ptr2);
    
    vj_mem_profiler_destroy(profiler);
}

static void test_gc_events(void) {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    vj_mem_profiler_gc_start(profiler);
    vj_mem_profiler_gc_end(profiler, 1000);
    
    TEST_ASSERT(profiler->stats.gc_cycles == 1);
    TEST_ASSERT(profiler->stats.gc_freed_bytes == 1000);
    
    vj_mem_profiler_gc_start(profiler);
    vj_mem_profiler_gc_end(profiler, 500);
    
    TEST_ASSERT(profiler->stats.gc_cycles == 2);
    TEST_ASSERT(profiler->stats.gc_freed_bytes == 1500);
    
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

static void test_memory_profiler_event_sink(void) {
    VjDiagnosticsProfileEventSink sink = {};
    sink.struct_size = sizeof(sink);
    sink.listener_id = 74;
    sink.callback = on_memory_event;
    TEST_ASSERT(vj_diagnostics_set_profile_event_sink(&sink) == VJ_DIAGNOSTICS_OK);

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
    TEST_ASSERT(g_memory_event_count == 4);
    TEST_ASSERT(g_memory_event_valid);
    TEST_ASSERT(g_memory_event_kinds[0] == VJ_DIAGNOSTICS_PROFILE_MEMORY_ALLOC);
    TEST_ASSERT(g_memory_event_kinds[1] == VJ_DIAGNOSTICS_PROFILE_MEMORY_FREE);
    TEST_ASSERT(g_memory_event_kinds[2] == VJ_DIAGNOSTICS_PROFILE_GC_START);
    TEST_ASSERT(g_memory_event_kinds[3] == VJ_DIAGNOSTICS_PROFILE_GC_END);
    TEST_ASSERT(g_memory_event_bytes[0] == 32);
    TEST_ASSERT(g_memory_event_bytes[1] == 32);
    TEST_ASSERT(g_memory_event_bytes[3] == 16);
    vj_diagnostics_set_profile_event_sink(nullptr);
    vj_mem_profiler_gc_start(profiler);
    TEST_ASSERT(g_memory_event_count == 4);
    free(ptr);
    vj_mem_profiler_destroy(profiler);
}

static void test_disabled_profiling(void) {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    vj_mem_profiler_disable(profiler);
    
    void* ptr = malloc(100);
    vj_mem_profiler_alloc(profiler, ptr, 100, "test.c", 1, "test");
    
    // Should not record when disabled
    TEST_ASSERT(profiler->stats.total_allocs == 0);
    
    free(ptr);
    vj_mem_profiler_destroy(profiler);
}

static void test_paused_profiling(void) {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    vj_mem_profiler_pause(profiler);
    
    void* ptr = malloc(100);
    vj_mem_profiler_alloc(profiler, ptr, 100, "test.c", 1, "test");
    
    // Should not record when paused
    TEST_ASSERT(profiler->stats.total_allocs == 0);
    
    vj_mem_profiler_resume(profiler);
    
    void* ptr2 = malloc(200);
    vj_mem_profiler_alloc(profiler, ptr2, 200, "test.c", 2, "test");
    
    TEST_ASSERT(profiler->stats.total_allocs == 1);
    
    free(ptr);
    free(ptr2);
    vj_mem_profiler_destroy(profiler);
}

// ============================================================================
// Site Tracking Tests
// ============================================================================

static void test_site_tracking(void) {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    void* ptr1 = malloc(100);
    vj_mem_profiler_alloc(profiler, ptr1, 100, "a.c", 10, "func_a");
    
    void* ptr2 = malloc(200);
    vj_mem_profiler_alloc(profiler, ptr2, 200, "b.c", 20, "func_b");
    
    void* ptr3 = malloc(150);
    vj_mem_profiler_alloc(profiler, ptr3, 150, "a.c", 10, "func_a");
    
    TEST_ASSERT(profiler->site_count == 2);
    
    size_t count;
    const VjAllocSiteStats* sites = vj_mem_profiler_sites(profiler, &count);
    TEST_ASSERT(count == 2);
    TEST_ASSERT(sites != nullptr);
    
    vj_mem_profiler_free(profiler, ptr1);
    vj_mem_profiler_free(profiler, ptr2);
    vj_mem_profiler_free(profiler, ptr3);
    
    free(ptr1);
    free(ptr2);
    free(ptr3);
    vj_mem_profiler_destroy(profiler);
}

static void test_top_sites(void) {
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

    TEST_ASSERT(count == 3);
    TEST_ASSERT(top[0].current_bytes == 500);  // Site B
    TEST_ASSERT(top[1].current_bytes == 300);  // Site A
    TEST_ASSERT(top[2].current_bytes == 100);  // Site C
    
    free(a1);
    free(a2);
    free(b1);
    free(c1);
    vj_mem_profiler_destroy(profiler);
}

// ============================================================================
// Histogram Tests
// ============================================================================

static void test_histogram(void) {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    // Allocate various sizes
    void* ptr1 = malloc(16);
    vj_mem_profiler_alloc(profiler, ptr1, 16, "test.c", 1, "t");
    
    void* ptr2 = malloc(100);
    vj_mem_profiler_alloc(profiler, ptr2, 100, "test.c", 2, "t");
    
    void* ptr3 = malloc(1000);
    vj_mem_profiler_alloc(profiler, ptr3, 1000, "test.c", 3, "t");
    
    const VjSizeHistogram* hist = vj_mem_profiler_histogram(profiler);
    TEST_ASSERT(hist != nullptr);
    
    // Check that buckets have counts
    size_t total_count = 0;
    for (size_t i = 0; i < VJ_PROFILE_SIZE_BUCKETS; i++) {
        total_count += hist->buckets[i];
    }
    TEST_ASSERT(total_count == 3);
    
    free(ptr1);
    free(ptr2);
    free(ptr3);
    vj_mem_profiler_destroy(profiler);
}

// ============================================================================
// Timeline Tests
// ============================================================================

static void test_timeline(void) {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    void* ptr = malloc(100);
    vj_mem_profiler_alloc(profiler, ptr, 100, "test.c", 1, "t");
    vj_mem_profiler_free(profiler, ptr);
    free(ptr);
    
    const VjMemTimeline* timeline = vj_mem_profiler_timeline(profiler);
    TEST_ASSERT(timeline != nullptr);
    TEST_ASSERT(timeline->count == 2);  // alloc + free
    
    vj_mem_profiler_destroy(profiler);
}

// ============================================================================
// Analysis Tests
// ============================================================================

static void test_fragmentation(void) {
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
    TEST_ASSERT(frag >= 0.0 && frag <= 1.0); // NOLINT(readability-simplify-boolean-expr): the range assertion intentionally checks both bounds.
    TEST_ASSERT(frag > 0.4);  // ~50% fragmentation expected
    
    for (int i = 1; i < 10; i += 2) {
        free(ptrs[i]);
    }
    vj_mem_profiler_destroy(profiler);
}

static void test_bytes_by_type(void) {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    void* ptr1 = malloc(100);
    vj_mem_profiler_alloc(profiler, ptr1, 100, "t.c", 1, "create_string");
    
    void* ptr2 = malloc(200);
    vj_mem_profiler_alloc(profiler, ptr2, 200, "t.c", 2, "create_array");
    
    void* ptr3 = malloc(150);
    vj_mem_profiler_alloc(profiler, ptr3, 150, "t.c", 3, "create_string_buffer");

    size_t const string_bytes = vj_mem_profiler_bytes_by_type(profiler, "string");
    TEST_ASSERT(string_bytes == 250);  // 100 + 150

    size_t const array_bytes = vj_mem_profiler_bytes_by_type(profiler, "array");
    TEST_ASSERT(array_bytes == 200);
    
    free(ptr1);
    free(ptr2);
    free(ptr3);
    vj_mem_profiler_destroy(profiler);
}

// ============================================================================
// Reporting Tests
// ============================================================================

static void test_report_text(void) {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    void* ptr = malloc(100);
    vj_mem_profiler_alloc(profiler, ptr, 100, "test.c", 1, "test");
    
    char buffer[1024];
    size_t const len = vj_mem_profiler_report(profiler, VJ_REPORT_TEXT, buffer, sizeof(buffer));

    TEST_ASSERT(len > 0);
    TEST_ASSERT(strstr(buffer, "Memory Profile") != nullptr);
    
    free(ptr);
    vj_mem_profiler_destroy(profiler);
}

static void test_report_json(void) {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    void* ptr = malloc(100);
    vj_mem_profiler_alloc(profiler, ptr, 100, "test.c", 1, "test");
    
    char buffer[1024];
    size_t const len = vj_mem_profiler_report(profiler, VJ_REPORT_JSON, buffer, sizeof(buffer));

    TEST_ASSERT(len > 0);
    TEST_ASSERT(buffer[0] == '{');
    TEST_ASSERT(strstr(buffer, "total_allocs") != nullptr);
    
    free(ptr);
    vj_mem_profiler_destroy(profiler);
}

static void test_report_csv(void) {
    VjMemProfiler* profiler = vj_mem_profiler_create();
    
    void* ptr = malloc(100);
    vj_mem_profiler_alloc(profiler, ptr, 100, "test.c", 1, "test");
    
    char buffer[1024];
    size_t const len = vj_mem_profiler_report(profiler, VJ_REPORT_CSV, buffer, sizeof(buffer));

    TEST_ASSERT(len > 0);
    TEST_ASSERT(strstr(buffer, "metric,value") != nullptr);
    
    free(ptr);
    vj_mem_profiler_destroy(profiler);
}

// ============================================================================
// Default Profiler Tests
// ============================================================================

static void test_default_profiler(void) {
    TEST_ASSERT(vj_default_profiler == nullptr);
    
    VJ_PROFILE_INIT();
    TEST_ASSERT(vj_default_profiler != nullptr);
    
    void* ptr = malloc(100);
    VJ_MEM_PROFILE_ALLOC(ptr, 100);
    VJ_MEM_PROFILE_FREE(ptr);
    free(ptr);
    
    TEST_ASSERT(vj_default_profiler->stats.total_allocs == 1);
    
    vj_mem_profiler_destroy(vj_default_profiler);
    vj_default_profiler = nullptr;
}

// ============================================================================
// Main
// ============================================================================

int main(void) {
    printf("Memory Profiling Tests\n");
    printf("======================\n\n");
    
    TEST_BEGIN();
    
    // Lifecycle tests
    printf("Lifecycle Tests:\n");
    TEST_RUN(test_profiler_create);
    TEST_RUN(test_profiler_create_with_config);
    TEST_RUN(test_profiler_enable_disable);
    TEST_RUN(test_profiler_pause_resume);
    TEST_RUN(test_profiler_reset);
    
    // Event tests
    printf("\nEvent Tests:\n");
    TEST_RUN(test_alloc_event);
    TEST_RUN(test_free_event);
    TEST_RUN(test_multiple_allocs);
    TEST_RUN(test_peak_tracking);
    TEST_RUN(test_gc_events);
    TEST_RUN(test_memory_profiler_event_sink);
    TEST_RUN(test_disabled_profiling);
    TEST_RUN(test_paused_profiling);
    
    // Site tests
    printf("\nSite Tests:\n");
    TEST_RUN(test_site_tracking);
    TEST_RUN(test_top_sites);
    
    // Histogram tests
    printf("\nHistogram Tests:\n");
    TEST_RUN(test_histogram);
    
    // Timeline tests
    printf("\nTimeline Tests:\n");
    TEST_RUN(test_timeline);
    
    // Analysis tests
    printf("\nAnalysis Tests:\n");
    TEST_RUN(test_fragmentation);
    TEST_RUN(test_bytes_by_type);
    
    // Reporting tests
    printf("\nReporting Tests:\n");
    TEST_RUN(test_report_text);
    TEST_RUN(test_report_json);
    TEST_RUN(test_report_csv);
    
    // Default profiler tests
    printf("\nDefault Profiler Tests:\n");
    TEST_RUN(test_default_profiler);
    
    TEST_END();
}

// NOLINTEND(misc-include-cleaner)
// NOLINTEND(readability-function-size)
// NOLINTEND(misc-static-assert)

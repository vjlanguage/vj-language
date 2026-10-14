/**
 * Tests for profiler utilities
 */

#include <cstdint>
#include "debug/diagnostics_abi.hpp"
#include <cstdio>
#define VJ_PROFILER_ENABLED 1
#include "test.h"
#include "vj/profiler.hpp"
#include "vj/profiler_view.hpp"
#include "debug/diagnostics_profile_events.hpp"

#include <cstring>
#include <ctime>


// Platform detection
#ifdef _WIN32
    #include <windows.h>
    // Windows implementation of sleep
    static void sleep_us(unsigned int microseconds) {
        // Convert microseconds to milliseconds, rounding up to ensure minimum sleep
        unsigned int milliseconds = (microseconds + 999) / 1000;
        if (milliseconds < 1) milliseconds = 1;  // Ensure at least 1ms
        Sleep(milliseconds);
    }
#else
    // POSIX implementation of sleep
    static void sleep_us(unsigned int microseconds) {
        struct timespec const ts = {.tv_sec = microseconds / 1000000,
                                    .tv_nsec = static_cast<long>(microseconds % 1000000U) * 1000L};
        nanosleep(&ts, nullptr);
    }
#endif

// ============================================================================
// Basic Lifecycle Tests
// ============================================================================

static void test_profiler_create_destroy(void) {
    vj::ProfilerGuard profiler = vj::ProfilerGuard::create();
    TEST_ASSERT(profiler, "Profiler should be created");
    TEST_ASSERT(profiler.view().enabled(), "Profiler should be enabled by default");
    TEST_ASSERT(profiler.view().entry_count() == 0, "Entry count should be 0");
    TEST_ASSERT(profiler.view().scope_depth() == 0, "Scope depth should be 0");
}

static void test_profiler_global(void) {
    VJProfiler const* p1 = vj_profiler_global();
    VJProfiler const* p2 = vj_profiler_global();
    TEST_ASSERT(p1 != nullptr, "Global profiler should exist");
    TEST_ASSERT(p1 == p2, "Global profiler should be singleton");
    
    // Reset for other tests
    vj_profiler_global_reset();
}

static void test_profiler_reset(void) {
    VJProfiler* profiler = vj_profiler_create();
    
    // Add some data
    vj_profiler_start(profiler, "test");
    vj_profiler_stop(profiler, "test");
    TEST_ASSERT(profiler->entry_count == 1, "Should have 1 entry");
    
    // Reset
    vj_profiler_reset(profiler);
    TEST_ASSERT(profiler->entry_count == 0, "Entry count should be 0 after reset");
    TEST_ASSERT(profiler->scope_depth == 0, "Scope depth should be 0 after reset");
    
    vj_profiler_destroy(profiler);
}

// ============================================================================
// Timing Tests
// ============================================================================

static void test_profiler_start_stop(void) {
    VJProfiler* profiler = vj_profiler_create();
    
    vj_profiler_start(profiler, "operation1");
    sleep_us(1000);  // Sleep 1ms
    vj_profiler_stop(profiler, "operation1");
    
    TEST_ASSERT(profiler->entry_count == 1, "Should have 1 entry");
    
    const VJProfileEntry* entry = vj_profiler_get_entry(profiler, "operation1");
    TEST_ASSERT(entry != nullptr, "Entry should exist");
    TEST_ASSERT(entry->call_count == 1, "Call count should be 1");
    TEST_ASSERT(entry->total_time_ns > 0, "Total time should be > 0");
    TEST_ASSERT(entry->total_time_ns >= 1000000, "Should be at least 1ms (1000000ns)");
    
    vj_profiler_destroy(profiler);
}

static void test_profiler_multiple_calls(void) {
    VJProfiler* profiler = vj_profiler_create();
    
    for (int i = 0; i < 5; i++) {
        vj_profiler_start(profiler, "repeated");
        sleep_us(100);  // 0.1ms
        vj_profiler_stop(profiler, "repeated");
    }
    
    const VJProfileEntry* entry = vj_profiler_get_entry(profiler, "repeated");
    TEST_ASSERT(entry != nullptr, "Entry should exist");
    TEST_ASSERT(entry->call_count == 5, "Call count should be 5");
    TEST_ASSERT(entry->total_time_ns >= 500000, "Should be at least 0.5ms");
    
    vj_profiler_destroy(profiler);
}

static void test_profiler_nested_scopes(void) {
    VJProfiler* profiler = vj_profiler_create();
    
    vj_profiler_start(profiler, "outer");
    sleep_us(1000);
    
    vj_profiler_start(profiler, "inner");
    sleep_us(1000);
    vj_profiler_stop(profiler, "inner");
    
    sleep_us(1000);
    vj_profiler_stop(profiler, "outer");
    
    TEST_ASSERT(profiler->entry_count == 2, "Should have 2 entries");
    
    const VJProfileEntry* outer = vj_profiler_get_entry(profiler, "outer");
    const VJProfileEntry* inner = vj_profiler_get_entry(profiler, "inner");
    
    TEST_ASSERT(outer != nullptr, "Outer entry should exist");
    TEST_ASSERT(inner != nullptr, "Inner entry should exist");
    
    // Outer should have more total time than inner
    TEST_ASSERT(outer->total_time_ns > inner->total_time_ns, 
                "Outer should have more total time");
    
    vj_profiler_destroy(profiler);
}

static void test_profiler_scope_enter_exit(void) {
    VJProfiler* profiler = vj_profiler_create();

    size_t const idx = vj_profiler_scope_enter(profiler, "scope1");
    TEST_ASSERT(idx == 0, "First index should be 0");
    TEST_ASSERT(profiler->scope_depth == 1, "Scope depth should be 1");
    
    sleep_us(1000);
    vj_profiler_scope_exit(profiler);
    
    TEST_ASSERT(profiler->scope_depth == 0, "Scope depth should be 0");
    TEST_ASSERT(profiler->entry_count == 1, "Entry count should be 1");
    
    const VJProfileEntry* entry = vj_profiler_get_entry(profiler, "scope1");
    TEST_ASSERT(entry != nullptr, "Entry should exist");
    TEST_ASSERT(entry->call_count == 1, "Call count should be 1");
    
    vj_profiler_destroy(profiler);
}

// ============================================================================
// Enable/Disable Tests
// ============================================================================

static void test_profiler_enable_disable(void) {
    VJProfiler* profiler = vj_profiler_create();
    
    // Disable profiling
    vj_profiler_set_enabled(profiler, false);
    
    vj_profiler_start(profiler, "disabled_op");
    vj_profiler_stop(profiler, "disabled_op");
    
    TEST_ASSERT(profiler->entry_count == 0, "Should have no entries when disabled");
    
    // Re-enable
    vj_profiler_set_enabled(profiler, true);
    
    vj_profiler_start(profiler, "enabled_op");
    vj_profiler_stop(profiler, "enabled_op");
    
    TEST_ASSERT(profiler->entry_count == 1, "Should have 1 entry when enabled");
    
    vj_profiler_destroy(profiler);
}

// ============================================================================
// Memory Tracking Tests
// ============================================================================

static void test_profiler_memory_tracking(void) {
    VJProfiler* profiler = vj_profiler_create();
    vj_profiler_set_memory_tracking(profiler, true);
    
    vj_profiler_alloc(profiler, 1024);
    TEST_ASSERT(profiler->current_memory == 1024, "Current memory should be 1024");
    TEST_ASSERT(profiler->total_allocations == 1, "Should have 1 allocation");
    
    vj_profiler_alloc(profiler, 2048);
    TEST_ASSERT(profiler->current_memory == 3072, "Current memory should be 3072");
    TEST_ASSERT(profiler->peak_memory == 3072, "Peak should be 3072");
    
    vj_profiler_free(profiler, 1024);
    TEST_ASSERT(profiler->current_memory == 2048, "Current memory should be 2048");
    TEST_ASSERT(profiler->peak_memory == 3072, "Peak should still be 3072");
    TEST_ASSERT(profiler->total_frees == 1, "Should have 1 free");
    
    vj_profiler_destroy(profiler);
}

static void test_profiler_memory_in_scope(void) {
    VJProfiler* profiler = vj_profiler_create();
    vj_profiler_set_memory_tracking(profiler, true);
    
    vj_profiler_start(profiler, "alloc_scope");
    vj_profiler_alloc(profiler, 4096);
    vj_profiler_stop(profiler, "alloc_scope");
    
    const VJProfileEntry* entry = vj_profiler_get_entry(profiler, "alloc_scope");
    TEST_ASSERT(entry != nullptr, "Entry should exist");
    TEST_ASSERT(entry->memory_allocated == 4096, "Should track 4096 bytes allocated");
    
    vj_profiler_destroy(profiler);
}

static int g_profile_event_count = 0;
static uint32_t g_profile_event_kinds[8] = {};
static uint64_t g_profile_event_source_id = 0;
static bool g_profile_event_valid = true;

static VjDiagnosticsResult on_profile_event(uint64_t listener_id,
                                            const VjDiagnosticsProfileEvent* event) {
    if (listener_id != 73 || !event || event->struct_size != sizeof(*event) ||
        event->source_id == 0 || g_profile_event_count >= 8) {
        g_profile_event_valid = false;
        return VJ_DIAGNOSTICS_INVALID_STATE;
    }
    g_profile_event_kinds[g_profile_event_count++] = event->kind;
    if (g_profile_event_source_id == 0) g_profile_event_source_id = event->source_id;
    if (event->source_id != g_profile_event_source_id) {
        g_profile_event_valid = false;
        return VJ_DIAGNOSTICS_INVALID_STATE;
    }
    return VJ_DIAGNOSTICS_OK;
}

static void test_profiler_event_sink(void) {
    VjDiagnosticsProfileEventSink sink = {};
    sink.struct_size = sizeof(sink);
    sink.listener_id = 73;
    sink.callback = on_profile_event;
    TEST_ASSERT(vj_diagnostics_set_profile_event_sink(&sink) == VJ_DIAGNOSTICS_OK,
                "Profile event sink should register");

    g_profile_event_count = 0;
    g_profile_event_source_id = 0;
    g_profile_event_valid = true;
    VJProfiler* profiler = vj_profiler_create();
    vj_profiler_start(profiler, "boundary");
    vj_profiler_stop(profiler, "boundary");
    vj_profiler_set_memory_tracking(profiler, true);
    vj_profiler_alloc(profiler, 64);
    vj_profiler_free(profiler, 64);
    TEST_ASSERT(g_profile_event_count == 4, "Enabled profiler should emit four boundary events");
    TEST_ASSERT(g_profile_event_valid, "Profile event callback contract should hold");
    TEST_ASSERT(g_profile_event_kinds[0] == VJ_DIAGNOSTICS_PROFILE_SCOPE_ENTER,
                "First event should enter scope");
    TEST_ASSERT(g_profile_event_kinds[1] == VJ_DIAGNOSTICS_PROFILE_SCOPE_EXIT,
                "Second event should exit scope");
    TEST_ASSERT(g_profile_event_kinds[2] == VJ_DIAGNOSTICS_PROFILE_MEMORY_ALLOC,
                "Third event should allocate memory");
    TEST_ASSERT(g_profile_event_kinds[3] == VJ_DIAGNOSTICS_PROFILE_MEMORY_FREE,
                "Fourth event should free memory");
    vj_diagnostics_set_profile_event_sink(nullptr);
    vj_profiler_start(profiler, "noSink");
    vj_profiler_stop(profiler, "noSink");
    TEST_ASSERT(g_profile_event_count == 4, "Cleared sink should add no event overhead path");
    vj_profiler_destroy(profiler);
}

// ============================================================================
// Utility Function Tests
// ============================================================================

static void test_profiler_format_time(void) {
    char buffer[64];
    
    vj_profiler_format_time(500, buffer, sizeof(buffer));
    TEST_ASSERT(strstr(buffer, "ns") != nullptr, "Should format as nanoseconds");
    
    vj_profiler_format_time(5000, buffer, sizeof(buffer));
    TEST_ASSERT(strstr(buffer, "µs") != nullptr || strstr(buffer, "us") != nullptr, 
                "Should format as microseconds");
    
    vj_profiler_format_time(5000000, buffer, sizeof(buffer));
    TEST_ASSERT(strstr(buffer, "ms") != nullptr, "Should format as milliseconds");
    
    vj_profiler_format_time(5000000000ULL, buffer, sizeof(buffer));
    TEST_ASSERT(strstr(buffer, "s") != nullptr, "Should format as seconds");
}

static void test_profiler_format_memory(void) {
    char buffer[64];
    
    vj_profiler_format_memory(512, buffer, sizeof(buffer));
    TEST_ASSERT(strstr(buffer, "B") != nullptr, "Should format as bytes");
    
    vj_profiler_format_memory(2048, buffer, sizeof(buffer));
    TEST_ASSERT(strstr(buffer, "KB") != nullptr, "Should format as KB");
    
    vj_profiler_format_memory(2 * static_cast<size_t>(1024) * 1024, buffer, sizeof(buffer));
    TEST_ASSERT(strstr(buffer, "MB") != nullptr, "Should format as MB");
}

static void test_profiler_timestamp(void) {
    uint64_t const t1 = vj_profiler_timestamp_ns();
    sleep_us(1000);
    uint64_t const t2 = vj_profiler_timestamp_ns();

    TEST_ASSERT(t2 > t1, "Timestamps should increase");
    TEST_ASSERT(t2 - t1 >= 1000000, "Should be at least 1ms apart");
}

// ============================================================================
// Entry Access Tests
// ============================================================================

static void test_profiler_get_entry(void) {
    VJProfiler* profiler = vj_profiler_create();
    
    vj_profiler_start(profiler, "entry1");
    vj_profiler_stop(profiler, "entry1");
    
    vj_profiler_start(profiler, "entry2");
    vj_profiler_stop(profiler, "entry2");
    
    TEST_ASSERT(vj_profiler_entry_count(profiler) == 2, "Should have 2 entries");
    
    const VJProfileEntry* e1 = vj_profiler_get_entry(profiler, "entry1");
    TEST_ASSERT(e1 != nullptr, "Entry1 should exist");
    TEST_ASSERT(strcmp(e1->name, "entry1") == 0, "Name should match");
    
    const VJProfileEntry* e2 = vj_profiler_get_entry_at(profiler, 1);
    TEST_ASSERT(e2 != nullptr, "Entry at index 1 should exist");
    
    const VJProfileEntry* missing = vj_profiler_get_entry(profiler, "nonexistent");
    TEST_ASSERT(missing == nullptr, "Nonexistent entry should be nullptr");
    
    const VJProfileEntry* oob = vj_profiler_get_entry_at(profiler, 100);
    TEST_ASSERT(oob == nullptr, "Out of bounds should be nullptr");
    
    vj_profiler_destroy(profiler);
}

// ============================================================================
// Report Tests
// ============================================================================

static void test_profiler_report_text(void) {
    VJProfiler* profiler = vj_profiler_create();
    
    vj_profiler_start(profiler, "report_test");
    sleep_us(1000);
    vj_profiler_stop(profiler, "report_test");
    
    // Just test that it doesn't crash
    printf("\n--- Profiler Text Report ---\n");
    vj_profiler_report(profiler, stdout, VJProfileFormat::VJ_PROFILE_FORMAT_TEXT);
    
    vj_profiler_destroy(profiler);
}

static void test_profiler_report_json(void) {
    VJProfiler* profiler = vj_profiler_create();
    
    vj_profiler_start(profiler, "json_test");
    sleep_us(500);
    vj_profiler_stop(profiler, "json_test");
    
    printf("\n--- Profiler JSON Report ---\n");
    vj_profiler_report(profiler, stdout, VJProfileFormat::VJ_PROFILE_FORMAT_JSON);
    
    vj_profiler_destroy(profiler);
}

// ============================================================================
// External Tool Detection Tests
// ============================================================================

static void test_profiler_external_detection(void) {
    // This test just verifies the functions work
    bool const detected = vj_profiler_external_detected();
    const char* name = vj_profiler_external_name();
    
    // Can't assert specific values since it depends on environment
    printf("External profiler detected: %s\n", detected ? "yes" : "no");
    if (name) {
        printf("Profiler name: %s\n", name);
    }
    
    // Marker should not crash
    vj_profiler_marker("test_marker");
}

// ============================================================================
// Macro Tests
// ============================================================================

static void test_profiler_macros(void) {
    vj_profiler_global_reset();
    
    VJ_PROFILE_START("macro_test");
    sleep_us(500);
    VJ_PROFILE_STOP("macro_test");
    
    VJProfiler* g = vj_profiler_global();
    TEST_ASSERT(g->entry_count == 1, "Should have 1 entry from macros");
    
    const VJProfileEntry* entry = vj_profiler_get_entry(g, "macro_test");
    TEST_ASSERT(entry != nullptr, "Entry from macro should exist");
    TEST_ASSERT(entry->call_count == 1, "Call count should be 1");
    
    // Clean up
    vj_profiler_global_reset();
}

// ============================================================================
// Main
// ============================================================================

static void run_profiler_lifecycle_tests(void) {
    TEST_RUN(test_profiler_create_destroy);
    TEST_RUN(test_profiler_global);
    TEST_RUN(test_profiler_reset);
}

static void run_profiler_measurement_tests(void) {
    TEST_RUN(test_profiler_start_stop);
    TEST_RUN(test_profiler_multiple_calls);
    TEST_RUN(test_profiler_nested_scopes);
    TEST_RUN(test_profiler_scope_enter_exit);
    TEST_RUN(test_profiler_enable_disable);
}

static void run_profiler_memory_tests(void) {
    TEST_RUN(test_profiler_memory_tracking);
    TEST_RUN(test_profiler_memory_in_scope);
    TEST_RUN(test_profiler_event_sink);
}

static void run_profiler_report_tests(void) {
    TEST_RUN(test_profiler_format_time);
    TEST_RUN(test_profiler_format_memory);
    TEST_RUN(test_profiler_timestamp);
    TEST_RUN(test_profiler_get_entry);
    TEST_RUN(test_profiler_report_text);
    TEST_RUN(test_profiler_report_json);
}

static void run_profiler_integration_tests(void) {
    TEST_RUN(test_profiler_external_detection);
    TEST_RUN(test_profiler_macros);
}

int main(void) {
    TEST_BEGIN();

    run_profiler_lifecycle_tests();
    run_profiler_measurement_tests();
    run_profiler_memory_tests();
    run_profiler_report_tests();
    run_profiler_integration_tests();
    
    TEST_END();
    return test_stats.failed;
}

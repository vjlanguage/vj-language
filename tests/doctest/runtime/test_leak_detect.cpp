/**
 * @file test_leak_detect.cpp
 * @brief Tests for memory leak detection module
 */

#include "doctest/doctest.h"

#include <cstdint>
#include "vj/leak_detect.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>


// ============================================================================
// Basic Tests
// ============================================================================

TEST_CASE("create_destroy") {
    VjLeakDetector* detector = vj_leak_create(nullptr);
    REQUIRE(detector != nullptr);
    REQUIRE(vj_leak_is_enabled(detector));
    REQUIRE(vj_leak_count(detector) == 0);
    
    vj_leak_destroy(detector);
}

TEST_CASE("create_with_options") {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.fill_freed_memory = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);
    REQUIRE(detector != nullptr);
    
    vj_leak_destroy(detector);
}

// ============================================================================
// Tracking Tests
// ============================================================================

TEST_CASE("track_alloc") {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);

    void* ptr = malloc(100);
    vj_leak_track_alloc(detector, ptr, 100, __FILE__, __LINE__, __func__);
    
    REQUIRE(vj_leak_count(detector) == 1);
    REQUIRE(vj_leak_bytes(detector) == 100);
    REQUIRE(vj_leak_is_tracked(detector, ptr));
    
    free(ptr);
    vj_leak_destroy(detector);
}

TEST_CASE("track_free") {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);

    void* ptr = malloc(100);
    vj_leak_track_alloc(detector, ptr, 100, __FILE__, __LINE__, __func__);

    bool const ok = vj_leak_track_free(detector, ptr, __FILE__, __LINE__, __func__);
    REQUIRE(ok);
    REQUIRE(vj_leak_count(detector) == 0);
    REQUIRE(!vj_leak_is_tracked(detector, ptr));
    
    free(ptr);
    vj_leak_destroy(detector);
}

TEST_CASE("track_multiple") {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);
    
    void* ptrs[10];
    for (int i = 0; i < 10; i++) {
        ptrs[i] = malloc(100);
        vj_leak_track_alloc(detector, ptrs[i], 100, __FILE__, __LINE__, __func__);
    }
    
    REQUIRE(vj_leak_count(detector) == 10);
    REQUIRE(vj_leak_bytes(detector) == 1000);
    
    // Free half
    for (int i = 0; i < 5; i++) {
        vj_leak_track_free(detector, ptrs[i], __FILE__, __LINE__, __func__);
        free(ptrs[i]);
    }
    
    REQUIRE(vj_leak_count(detector) == 5);
    REQUIRE(vj_leak_bytes(detector) == 500);
    
    // Free rest
    for (int i = 5; i < 10; i++) {
        vj_leak_track_free(detector, ptrs[i], __FILE__, __LINE__, __func__);
        free(ptrs[i]);
    }
    
    REQUIRE(vj_leak_count(detector) == 0);
    
    vj_leak_destroy(detector);
}

// ============================================================================
// Wrapped Allocation Tests
// ============================================================================

TEST_CASE("leak_malloc") {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);

    void* ptr = vj_leak_malloc(detector, 256, __FILE__, __LINE__, __func__);
    REQUIRE(ptr != nullptr);
    REQUIRE(vj_leak_count(detector) == 1);
    REQUIRE(vj_leak_bytes(detector) == 256);
    
    vj_leak_free(detector, ptr, __FILE__, __LINE__, __func__);
    REQUIRE(vj_leak_count(detector) == 0);
    
    vj_leak_destroy(detector);
}

TEST_CASE("leak_calloc") {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);
    
    int* arr = static_cast<int*>(vj_leak_calloc(detector, 10, sizeof(int), __FILE__, __LINE__, __func__));
    REQUIRE(arr != nullptr);
    
    // Verify zeroed
    for (int i = 0; i < 10; i++) {
        REQUIRE(arr[i] == 0);
    }
    
    vj_leak_free(detector, arr, __FILE__, __LINE__, __func__);
    vj_leak_destroy(detector);
}

TEST_CASE("leak_realloc") {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);
    
    // Initial alloc
    void* ptr = vj_leak_malloc(detector, 100, __FILE__, __LINE__, __func__);
    memset(ptr, 0xAB, 100);
    
    // Realloc larger
    void* ptr2 = vj_leak_realloc(detector, ptr, 200, __FILE__, __LINE__, __func__);
    REQUIRE(ptr2 != nullptr);
    REQUIRE(vj_leak_bytes(detector) == 200);
    
    // Verify data preserved
    unsigned char const* bytes = static_cast<unsigned char*>(ptr2);
    for (int i = 0; i < 100; i++) {
        REQUIRE(bytes[i] == 0xAB);
    }
    
    vj_leak_free(detector, ptr2, __FILE__, __LINE__, __func__);
    vj_leak_destroy(detector);
}

TEST_CASE("leak_realloc_null") {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);
    
    // Realloc nullptr is like malloc
    void* ptr = vj_leak_realloc(detector, nullptr, 100, __FILE__, __LINE__, __func__);
    REQUIRE(ptr != nullptr);
    REQUIRE(vj_leak_count(detector) == 1);
    
    vj_leak_free(detector, ptr, __FILE__, __LINE__, __func__);
    vj_leak_destroy(detector);
}

// ============================================================================
// Statistics Tests
// ============================================================================

TEST_CASE("stats") {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);
    
    void* ptrs[5];
    for (int i = 0; i < 5; i++) {
        ptrs[i] = vj_leak_malloc(detector, 100, __FILE__, __LINE__, __func__);
    }
    
    VjLeakStats stats;
    vj_leak_get_stats(detector, &stats);
    
    REQUIRE(stats.total_allocations == 5);
    REQUIRE(stats.current_allocations == 5);
    REQUIRE(stats.current_bytes == 500);
    REQUIRE(stats.peak_allocations >= 5);
    REQUIRE(stats.peak_bytes >= 500);
    
    for (int i = 0; i < 5; i++) {
        vj_leak_free(detector, ptrs[i], __FILE__, __LINE__, __func__);
    }
    
    vj_leak_get_stats(detector, &stats);
    REQUIRE(stats.total_frees == 5);
    REQUIRE(stats.current_allocations == 0);
    
    vj_leak_destroy(detector);
}

TEST_CASE("peak_tracking") {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);
    
    // Allocate 5
    void* ptrs[7];  // Need extra space for new allocations
    for (int i = 0; i < 5; i++) {
        ptrs[i] = vj_leak_malloc(detector, 100, __FILE__, __LINE__, __func__);
    }
    
    // Free first 3
    for (int i = 0; i < 3; i++) {
        vj_leak_free(detector, ptrs[i], __FILE__, __LINE__, __func__);
    }
    
    // Allocate 2 more (into slots 5,6 to not overwrite 3,4)
    ptrs[5] = vj_leak_malloc(detector, 100, __FILE__, __LINE__, __func__);
    ptrs[6] = vj_leak_malloc(detector, 100, __FILE__, __LINE__, __func__);
    
    VjLeakStats stats;
    vj_leak_get_stats(detector, &stats);
    
    REQUIRE(stats.peak_allocations == 5);  // Max was 5
    REQUIRE(stats.current_allocations == 4);  // 2 remaining (3,4) + 2 new (5,6)
    
    // Free remaining: indices 3,4,5,6
    vj_leak_free(detector, ptrs[3], __FILE__, __LINE__, __func__);
    vj_leak_free(detector, ptrs[4], __FILE__, __LINE__, __func__);
    vj_leak_free(detector, ptrs[5], __FILE__, __LINE__, __func__);
    vj_leak_free(detector, ptrs[6], __FILE__, __LINE__, __func__);
    
    vj_leak_destroy(detector);
}

// ============================================================================
// Get Record Tests
// ============================================================================

TEST_CASE("get_record") {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);

    void* ptr = vj_leak_malloc(detector, 123, __FILE__, 999, "test_func");

    const VjAllocRecord* record = vj_leak_get_record(detector, ptr);
    REQUIRE(record != nullptr);
    REQUIRE(record->ptr == ptr);
    REQUIRE(record->size == 123);
    REQUIRE(record->line == 999);
    REQUIRE(strcmp(record->func, "test_func") == 0);
    REQUIRE(!record->freed);
    
    vj_leak_free(detector, ptr, __FILE__, __LINE__, __func__);
    
    record = vj_leak_get_record(detector, ptr);
    REQUIRE(record != nullptr);
    REQUIRE(record->freed);
    
    vj_leak_destroy(detector);
}

// ============================================================================
// Enable/Disable Tests
// ============================================================================

TEST_CASE("enable_disable") {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);
    
    REQUIRE(vj_leak_is_enabled(detector));
    
    vj_leak_set_enabled(detector, false);
    REQUIRE(!vj_leak_is_enabled(detector));
    
    // Allocations while disabled aren't tracked
    void* ptr = malloc(100);
    vj_leak_track_alloc(detector, ptr, 100, __FILE__, __LINE__, __func__);
    REQUIRE(vj_leak_count(detector) == 0);
    free(ptr);
    
    vj_leak_set_enabled(detector, true);
    
    ptr = malloc(100);
    vj_leak_track_alloc(detector, ptr, 100, __FILE__, __LINE__, __func__);
    REQUIRE(vj_leak_count(detector) == 1);
    vj_leak_track_free(detector, ptr, __FILE__, __LINE__, __func__);
    free(ptr);
    
    vj_leak_destroy(detector);
}

// ============================================================================
// Reset Tests
// ============================================================================

TEST_CASE("reset") {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);

    void* ptr = malloc(100);
    vj_leak_track_alloc(detector, ptr, 100, __FILE__, __LINE__, __func__);
    REQUIRE(vj_leak_count(detector) == 1);
    
    vj_leak_reset(detector);
    
    REQUIRE(vj_leak_count(detector) == 0);
    REQUIRE(vj_leak_bytes(detector) == 0);
    
    VjLeakStats stats;
    vj_leak_get_stats(detector, &stats);
    REQUIRE(stats.total_allocations == 0);
    
    free(ptr);
    vj_leak_destroy(detector);
}

// ============================================================================
// Marker Tests
// ============================================================================

TEST_CASE("markers") {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);
    
    // Allocate before marker
    void* ptr1 = vj_leak_malloc(detector, 100, __FILE__, __LINE__, __func__);

    uint64_t const marker = vj_leak_mark(detector);

    // Allocate after marker
    void* ptr2 = vj_leak_malloc(detector, 100, __FILE__, __LINE__, __func__);
    void* ptr3 = vj_leak_malloc(detector, 100, __FILE__, __LINE__, __func__);

    REQUIRE(vj_leak_check_since(detector, marker) == 2);
    
    vj_leak_free(detector, ptr2, __FILE__, __LINE__, __func__);
    REQUIRE(vj_leak_check_since(detector, marker) == 1);
    
    vj_leak_free(detector, ptr1, __FILE__, __LINE__, __func__);
    vj_leak_free(detector, ptr3, __FILE__, __LINE__, __func__);
    
    vj_leak_destroy(detector);
}

// ============================================================================
// Iteration Tests
// ============================================================================

static size_t iter_count = 0;
static size_t iter_total_size = 0;

static bool count_leaks(const VjAllocRecord* record, void* user_data) {
    (void)user_data;
    iter_count++;
    iter_total_size += record->size;
    return true;
}

TEST_CASE("foreach") {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);
    
    void* ptrs[3];
    ptrs[0] = vj_leak_malloc(detector, 100, __FILE__, __LINE__, __func__);
    ptrs[1] = vj_leak_malloc(detector, 200, __FILE__, __LINE__, __func__);
    ptrs[2] = vj_leak_malloc(detector, 300, __FILE__, __LINE__, __func__);
    
    iter_count = 0;
    iter_total_size = 0;

    size_t const count = vj_leak_foreach(detector, count_leaks, nullptr);

    REQUIRE(count == 3);
    REQUIRE(iter_count == 3);
    REQUIRE(iter_total_size == 600);
    
    for (int i = 0; i < 3; i++) {
        vj_leak_free(detector, ptrs[i], __FILE__, __LINE__, __func__);
    }
    
    vj_leak_destroy(detector);
}

// ============================================================================
// Report Tests
// ============================================================================

TEST_CASE("report_to_string_text") {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);

    void* ptr = vj_leak_malloc(detector, 100, __FILE__, __LINE__, __func__);

    char* report = vj_leak_report_to_string(detector,
                                            VjLeakReportType::VJ_LEAK_REPORT_DETAILED,
                                            VjLeakReportFormat::VJ_LEAK_FORMAT_TEXT);
    REQUIRE(report != nullptr);
    REQUIRE(strstr(report, "Memory Leak Report") != nullptr);
    REQUIRE(strstr(report, "Current Leaks: 1") != nullptr);
    
    free(report);
    vj_leak_free(detector, ptr, __FILE__, __LINE__, __func__);
    vj_leak_destroy(detector);
}

TEST_CASE("report_to_string_json") {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);

    void* ptr = vj_leak_malloc(detector, 100, __FILE__, __LINE__, __func__);

    char* report = vj_leak_report_to_string(detector,
                                            VjLeakReportType::VJ_LEAK_REPORT_DETAILED,
                                            VjLeakReportFormat::VJ_LEAK_FORMAT_JSON);
    REQUIRE(report != nullptr);
    REQUIRE(strstr(report, "\"current_leaks\": 1") != nullptr);
    REQUIRE(strstr(report, "\"leaks\"") != nullptr);
    
    free(report);
    vj_leak_free(detector, ptr, __FILE__, __LINE__, __func__);
    vj_leak_destroy(detector);
}

TEST_CASE("report_to_string_csv") {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);

    void* ptr = vj_leak_malloc(detector, 100, __FILE__, __LINE__, __func__);

    char* report = vj_leak_report_to_string(detector,
                                            VjLeakReportType::VJ_LEAK_REPORT_DETAILED,
                                            VjLeakReportFormat::VJ_LEAK_FORMAT_CSV);
    REQUIRE(report != nullptr);
    REQUIRE(strstr(report, "ptr,size,file,line,func,freed") != nullptr);
    
    free(report);
    vj_leak_free(detector, ptr, __FILE__, __LINE__, __func__);
    vj_leak_destroy(detector);
}

// ============================================================================
// Boundary Checking Tests
// ============================================================================

TEST_CASE("boundary_intact") {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = true;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);

    void* ptr = vj_leak_malloc(detector, 100, __FILE__, __LINE__, __func__);
    REQUIRE(ptr != nullptr);
    
    // Use normally
    memset(ptr, 0, 100);
    
    // Check boundaries
    REQUIRE(vj_leak_check_ptr_boundaries(detector, ptr));

    size_t const violations = vj_leak_check_boundaries(detector);
    REQUIRE(violations == 0);
    
    vj_leak_free(detector, ptr, __FILE__, __LINE__, __func__);
    vj_leak_destroy(detector);
}

// ============================================================================
// Double Free Detection Tests
// ============================================================================

TEST_CASE("double_free_detection") {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    options.abort_on_double_free = false;  // Don't abort in test
    
    VjLeakDetector* detector = vj_leak_create(&options);

    void* ptr = malloc(100);
    vj_leak_track_alloc(detector, ptr, 100, __FILE__, __LINE__, __func__);
    
    // First free is OK
    bool ok = vj_leak_track_free(detector, ptr, __FILE__, __LINE__, __func__);
    REQUIRE(ok);
    
    // Second free detected as error
    ok = vj_leak_track_free(detector, ptr, __FILE__, __LINE__, __func__);
    REQUIRE(!ok);
    
    VjLeakStats stats;
    vj_leak_get_stats(detector, &stats);
    REQUIRE(stats.double_frees_detected == 1);
    
    free(ptr);
    vj_leak_destroy(detector);
}

// ============================================================================
// Null Free Tests
// ============================================================================

TEST_CASE("null_free") {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);
    
    // Free nullptr - should not crash
    bool const ok = vj_leak_track_free(detector, nullptr, __FILE__, __LINE__, __func__);
    REQUIRE(ok);  // nullptr free is valid
    
    VjLeakStats stats;
    vj_leak_get_stats(detector, &stats);
    REQUIRE(stats.null_frees == 1);
    
    vj_leak_destroy(detector);
}


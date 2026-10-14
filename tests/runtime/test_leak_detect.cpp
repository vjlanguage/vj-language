/**
 * @file test_leak_detect.cpp
 * @brief Tests for memory leak detection module
 */

#include <cstdint>
#include "vj/leak_detect.hpp"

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
        std::abort(); \
    } \
} while(0)

// ============================================================================
// Basic Tests
// ============================================================================

static void test_create_destroy(void) {
    VjLeakDetector* detector = vj_leak_create(nullptr);
    TEST_ASSERT(detector != nullptr);
    TEST_ASSERT(vj_leak_is_enabled(detector));
    TEST_ASSERT(vj_leak_count(detector) == 0);
    
    vj_leak_destroy(detector);
}

static void test_create_with_options(void) {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.fill_freed_memory = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);
    TEST_ASSERT(detector != nullptr);
    
    vj_leak_destroy(detector);
}

// ============================================================================
// Tracking Tests
// ============================================================================

static void test_track_alloc(void) {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);

    void* ptr = malloc(100);
    vj_leak_track_alloc(detector, ptr, 100, __FILE__, __LINE__, __func__);
    
    TEST_ASSERT(vj_leak_count(detector) == 1);
    TEST_ASSERT(vj_leak_bytes(detector) == 100);
    TEST_ASSERT(vj_leak_is_tracked(detector, ptr));
    
    free(ptr);
    vj_leak_destroy(detector);
}

static void test_track_free(void) {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);

    void* ptr = malloc(100);
    vj_leak_track_alloc(detector, ptr, 100, __FILE__, __LINE__, __func__);

    bool const ok = vj_leak_track_free(detector, ptr, __FILE__, __LINE__, __func__);
    TEST_ASSERT(ok);
    TEST_ASSERT(vj_leak_count(detector) == 0);
    TEST_ASSERT(!vj_leak_is_tracked(detector, ptr));
    
    free(ptr);
    vj_leak_destroy(detector);
}

static void test_track_multiple(void) {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);
    
    void* ptrs[10];
    for (int i = 0; i < 10; i++) {
        ptrs[i] = malloc(100);
        vj_leak_track_alloc(detector, ptrs[i], 100, __FILE__, __LINE__, __func__);
    }
    
    TEST_ASSERT(vj_leak_count(detector) == 10);
    TEST_ASSERT(vj_leak_bytes(detector) == 1000);
    
    // Free half
    for (int i = 0; i < 5; i++) {
        vj_leak_track_free(detector, ptrs[i], __FILE__, __LINE__, __func__);
        free(ptrs[i]);
    }
    
    TEST_ASSERT(vj_leak_count(detector) == 5);
    TEST_ASSERT(vj_leak_bytes(detector) == 500);
    
    // Free rest
    for (int i = 5; i < 10; i++) {
        vj_leak_track_free(detector, ptrs[i], __FILE__, __LINE__, __func__);
        free(ptrs[i]);
    }
    
    TEST_ASSERT(vj_leak_count(detector) == 0);
    
    vj_leak_destroy(detector);
}

// ============================================================================
// Wrapped Allocation Tests
// ============================================================================

static void test_leak_malloc(void) {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);

    void* ptr = vj_leak_malloc(detector, 256, __FILE__, __LINE__, __func__);
    TEST_ASSERT(ptr != nullptr);
    TEST_ASSERT(vj_leak_count(detector) == 1);
    TEST_ASSERT(vj_leak_bytes(detector) == 256);
    
    vj_leak_free(detector, ptr, __FILE__, __LINE__, __func__);
    TEST_ASSERT(vj_leak_count(detector) == 0);
    
    vj_leak_destroy(detector);
}

static void test_leak_calloc(void) {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);
    
    int* arr = static_cast<int*>(vj_leak_calloc(detector, 10, sizeof(int), __FILE__, __LINE__, __func__));
    TEST_ASSERT(arr != nullptr);
    
    // Verify zeroed
    for (int i = 0; i < 10; i++) {
        TEST_ASSERT(arr[i] == 0);
    }
    
    vj_leak_free(detector, arr, __FILE__, __LINE__, __func__);
    vj_leak_destroy(detector);
}

static void test_leak_realloc(void) {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);
    
    // Initial alloc
    void* ptr = vj_leak_malloc(detector, 100, __FILE__, __LINE__, __func__);
    memset(ptr, 0xAB, 100);
    
    // Realloc larger
    void* ptr2 = vj_leak_realloc(detector, ptr, 200, __FILE__, __LINE__, __func__);
    TEST_ASSERT(ptr2 != nullptr);
    TEST_ASSERT(vj_leak_bytes(detector) == 200);
    
    // Verify data preserved
    unsigned char const* bytes = static_cast<unsigned char*>(ptr2);
    for (int i = 0; i < 100; i++) {
        TEST_ASSERT(bytes[i] == 0xAB);
    }
    
    vj_leak_free(detector, ptr2, __FILE__, __LINE__, __func__);
    vj_leak_destroy(detector);
}

static void test_leak_realloc_null(void) {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);
    
    // Realloc nullptr is like malloc
    void* ptr = vj_leak_realloc(detector, nullptr, 100, __FILE__, __LINE__, __func__);
    TEST_ASSERT(ptr != nullptr);
    TEST_ASSERT(vj_leak_count(detector) == 1);
    
    vj_leak_free(detector, ptr, __FILE__, __LINE__, __func__);
    vj_leak_destroy(detector);
}

// ============================================================================
// Statistics Tests
// ============================================================================

static void test_stats(void) {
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
    
    TEST_ASSERT(stats.total_allocations == 5);
    TEST_ASSERT(stats.current_allocations == 5);
    TEST_ASSERT(stats.current_bytes == 500);
    TEST_ASSERT(stats.peak_allocations >= 5);
    TEST_ASSERT(stats.peak_bytes >= 500);
    
    for (int i = 0; i < 5; i++) {
        vj_leak_free(detector, ptrs[i], __FILE__, __LINE__, __func__);
    }
    
    vj_leak_get_stats(detector, &stats);
    TEST_ASSERT(stats.total_frees == 5);
    TEST_ASSERT(stats.current_allocations == 0);
    
    vj_leak_destroy(detector);
}

static void test_peak_tracking(void) {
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
    
    TEST_ASSERT(stats.peak_allocations == 5);  // Max was 5
    TEST_ASSERT(stats.current_allocations == 4);  // 2 remaining (3,4) + 2 new (5,6)
    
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

static void test_get_record(void) {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);

    void* ptr = vj_leak_malloc(detector, 123, __FILE__, 999, "test_func");

    const VjAllocRecord* record = vj_leak_get_record(detector, ptr);
    TEST_ASSERT(record != nullptr);
    TEST_ASSERT(record->ptr == ptr);
    TEST_ASSERT(record->size == 123);
    TEST_ASSERT(record->line == 999);
    TEST_ASSERT(strcmp(record->func, "test_func") == 0);
    TEST_ASSERT(!record->freed);
    
    vj_leak_free(detector, ptr, __FILE__, __LINE__, __func__);
    
    record = vj_leak_get_record(detector, ptr);
    TEST_ASSERT(record != nullptr);
    TEST_ASSERT(record->freed);
    
    vj_leak_destroy(detector);
}

// ============================================================================
// Enable/Disable Tests
// ============================================================================

static void test_enable_disable(void) {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);
    
    TEST_ASSERT(vj_leak_is_enabled(detector));
    
    vj_leak_set_enabled(detector, false);
    TEST_ASSERT(!vj_leak_is_enabled(detector));
    
    // Allocations while disabled aren't tracked
    void* ptr = malloc(100);
    vj_leak_track_alloc(detector, ptr, 100, __FILE__, __LINE__, __func__);
    TEST_ASSERT(vj_leak_count(detector) == 0);
    free(ptr);
    
    vj_leak_set_enabled(detector, true);
    
    ptr = malloc(100);
    vj_leak_track_alloc(detector, ptr, 100, __FILE__, __LINE__, __func__);
    TEST_ASSERT(vj_leak_count(detector) == 1);
    vj_leak_track_free(detector, ptr, __FILE__, __LINE__, __func__);
    free(ptr);
    
    vj_leak_destroy(detector);
}

// ============================================================================
// Reset Tests
// ============================================================================

static void test_reset(void) {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);

    void* ptr = malloc(100);
    vj_leak_track_alloc(detector, ptr, 100, __FILE__, __LINE__, __func__);
    TEST_ASSERT(vj_leak_count(detector) == 1);
    
    vj_leak_reset(detector);
    
    TEST_ASSERT(vj_leak_count(detector) == 0);
    TEST_ASSERT(vj_leak_bytes(detector) == 0);
    
    VjLeakStats stats;
    vj_leak_get_stats(detector, &stats);
    TEST_ASSERT(stats.total_allocations == 0);
    
    free(ptr);
    vj_leak_destroy(detector);
}

// ============================================================================
// Marker Tests
// ============================================================================

static void test_markers(void) {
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

    TEST_ASSERT(vj_leak_check_since(detector, marker) == 2);
    
    vj_leak_free(detector, ptr2, __FILE__, __LINE__, __func__);
    TEST_ASSERT(vj_leak_check_since(detector, marker) == 1);
    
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

static void test_foreach(void) {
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

    TEST_ASSERT(count == 3);
    TEST_ASSERT(iter_count == 3);
    TEST_ASSERT(iter_total_size == 600);
    
    for (int i = 0; i < 3; i++) {
        vj_leak_free(detector, ptrs[i], __FILE__, __LINE__, __func__);
    }
    
    vj_leak_destroy(detector);
}

// ============================================================================
// Report Tests
// ============================================================================

static void test_report_to_string_text(void) {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);

    void* ptr = vj_leak_malloc(detector, 100, __FILE__, __LINE__, __func__);

    char* report = vj_leak_report_to_string(detector,
                                            VjLeakReportType::VJ_LEAK_REPORT_DETAILED,
                                            VjLeakReportFormat::VJ_LEAK_FORMAT_TEXT);
    TEST_ASSERT(report != nullptr);
    TEST_ASSERT(strstr(report, "Memory Leak Report") != nullptr);
    TEST_ASSERT(strstr(report, "Current Leaks: 1") != nullptr);
    
    free(report);
    vj_leak_free(detector, ptr, __FILE__, __LINE__, __func__);
    vj_leak_destroy(detector);
}

static void test_report_to_string_json(void) {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);

    void* ptr = vj_leak_malloc(detector, 100, __FILE__, __LINE__, __func__);

    char* report = vj_leak_report_to_string(detector,
                                            VjLeakReportType::VJ_LEAK_REPORT_DETAILED,
                                            VjLeakReportFormat::VJ_LEAK_FORMAT_JSON);
    TEST_ASSERT(report != nullptr);
    TEST_ASSERT(strstr(report, "\"current_leaks\": 1") != nullptr);
    TEST_ASSERT(strstr(report, "\"leaks\"") != nullptr);
    
    free(report);
    vj_leak_free(detector, ptr, __FILE__, __LINE__, __func__);
    vj_leak_destroy(detector);
}

static void test_report_to_string_csv(void) {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);

    void* ptr = vj_leak_malloc(detector, 100, __FILE__, __LINE__, __func__);

    char* report = vj_leak_report_to_string(detector,
                                            VjLeakReportType::VJ_LEAK_REPORT_DETAILED,
                                            VjLeakReportFormat::VJ_LEAK_FORMAT_CSV);
    TEST_ASSERT(report != nullptr);
    TEST_ASSERT(strstr(report, "ptr,size,file,line,func,freed") != nullptr);
    
    free(report);
    vj_leak_free(detector, ptr, __FILE__, __LINE__, __func__);
    vj_leak_destroy(detector);
}

// ============================================================================
// Boundary Checking Tests
// ============================================================================

static void test_boundary_intact(void) {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = true;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);

    void* ptr = vj_leak_malloc(detector, 100, __FILE__, __LINE__, __func__);
    TEST_ASSERT(ptr != nullptr);
    
    // Use normally
    memset(ptr, 0, 100);
    
    // Check boundaries
    TEST_ASSERT(vj_leak_check_ptr_boundaries(detector, ptr));

    size_t const violations = vj_leak_check_boundaries(detector);
    TEST_ASSERT(violations == 0);
    
    vj_leak_free(detector, ptr, __FILE__, __LINE__, __func__);
    vj_leak_destroy(detector);
}

// ============================================================================
// Double Free Detection Tests
// ============================================================================

static void test_double_free_detection(void) {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    options.abort_on_double_free = false;  // Don't abort in test
    
    VjLeakDetector* detector = vj_leak_create(&options);

    void* ptr = malloc(100);
    vj_leak_track_alloc(detector, ptr, 100, __FILE__, __LINE__, __func__);
    
    // First free is OK
    bool ok = vj_leak_track_free(detector, ptr, __FILE__, __LINE__, __func__);
    TEST_ASSERT(ok);
    
    // Second free detected as error
    ok = vj_leak_track_free(detector, ptr, __FILE__, __LINE__, __func__);
    TEST_ASSERT(!ok);
    
    VjLeakStats stats;
    vj_leak_get_stats(detector, &stats);
    TEST_ASSERT(stats.double_frees_detected == 1);
    
    free(ptr);
    vj_leak_destroy(detector);
}

// ============================================================================
// Null Free Tests
// ============================================================================

static void test_null_free(void) {
    VjLeakOptions options = vj_leak_default_options();
    options.check_boundaries = false;
    options.report_on_exit = false;
    
    VjLeakDetector* detector = vj_leak_create(&options);
    
    // Free nullptr - should not crash
    bool const ok = vj_leak_track_free(detector, nullptr, __FILE__, __LINE__, __func__);
    TEST_ASSERT(ok);  // nullptr free is valid
    
    VjLeakStats stats;
    vj_leak_get_stats(detector, &stats);
    TEST_ASSERT(stats.null_frees == 1);
    
    vj_leak_destroy(detector);
}

// ============================================================================
// Main
// ============================================================================

static void run_basic_leak_tests(void) {
    printf("Basic Tests:\n");
    TEST_RUN(test_create_destroy);
    TEST_RUN(test_create_with_options);
}

static void run_tracking_tests(void) {
    printf("\nTracking Tests:\n");
    TEST_RUN(test_track_alloc);
    TEST_RUN(test_track_free);
    TEST_RUN(test_track_multiple);
}

static void run_wrapped_allocation_tests(void) {
    printf("\nWrapped Allocation Tests:\n");
    TEST_RUN(test_leak_malloc);
    TEST_RUN(test_leak_calloc);
    TEST_RUN(test_leak_realloc);
    TEST_RUN(test_leak_realloc_null);
}

static void run_statistics_tests(void) {
    printf("\nStatistics Tests:\n");
    TEST_RUN(test_stats);
    TEST_RUN(test_peak_tracking);
}

static void run_record_and_state_tests(void) {
    printf("\nGet Record Tests:\n");
    TEST_RUN(test_get_record);
    
    // Enable/disable tests
    printf("\nEnable/Disable Tests:\n");
    TEST_RUN(test_enable_disable);
    printf("\nReset Tests:\n");
    TEST_RUN(test_reset);
    printf("\nMarker Tests:\n");
    TEST_RUN(test_markers);
    printf("\nIteration Tests:\n");
    TEST_RUN(test_foreach);
}

static void run_report_and_boundary_tests(void) {
    printf("\nReport Tests:\n");
    TEST_RUN(test_report_to_string_text);
    TEST_RUN(test_report_to_string_json);
    TEST_RUN(test_report_to_string_csv);
    
    // Boundary tests
    printf("\nBoundary Tests:\n");
    TEST_RUN(test_boundary_intact);
}

static void run_invalid_free_tests(void) {
    printf("\nDouble Free Tests:\n");
    TEST_RUN(test_double_free_detection);
    
    // Null free tests
    printf("\nNull Free Tests:\n");
    TEST_RUN(test_null_free);
}

int main(void) {
    printf("Leak Detection Tests\n");
    printf("====================\n\n");
    TEST_BEGIN();
    run_basic_leak_tests();
    run_tracking_tests();
    run_wrapped_allocation_tests();
    run_statistics_tests();
    run_record_and_state_tests();
    run_report_and_boundary_tests();
    run_invalid_free_tests();
    
    TEST_END();
}

/**
 * @file test_linker_diagnostics.cpp
 * @brief Unit tests for linker diagnostics subsystem
 */

#include "vj/linker_diagnostics.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>


// ============================================================================
// Test Framework
// ============================================================================

static int tests_run = 0;
static int tests_passed = 0;

#define TEST(name) [[maybe_unused]] static void test_##name(void)
#define RUN_TEST(name) do { \
    printf("  Testing %s...", #name); \
    tests_run++; \
    test_##name(); \
    tests_passed++; \
    printf(" PASSED\n"); \
} while(0)

#define ASSERT(cond) do { \
    if (!(cond)) { \
        printf(" FAILED at line %d: %s\n", __LINE__, #cond); \
        std::abort(); \
    } \
} while(0)

#define ASSERT_EQ(a, b) ASSERT((a) == (b))
#define ASSERT_TRUE(cond) ASSERT(cond)
#define ASSERT_FALSE(cond) ASSERT(!(cond))
#define ASSERT_NOT_NULL(p) ASSERT((p) != nullptr)
#define ASSERT_NULL(p) ASSERT((p) == nullptr)
#define ASSERT_STR_EQ(a, b) ASSERT(strcmp((a), (b)) == 0)

// ============================================================================
// Test Enhanced Error Messages (6.1)
// ============================================================================

TEST(linker_error_create_basic) {
    LinkerError* error = linker_error_create(LINKER_ERROR_UNDEFINED_SYMBOL, "Undefined symbol: foo");
    
    ASSERT_NOT_NULL(error);
    ASSERT_EQ(error->type, LINKER_ERROR_UNDEFINED_SYMBOL);
    ASSERT_STR_EQ(error->message, "Undefined symbol: foo");
    
    linker_error_free(error);
}

TEST(linker_error_add_context) {
    LinkerError* error = linker_error_create(LINKER_ERROR_UNDEFINED_SYMBOL, "Undefined symbol: main");
    
    linker_error_add_context(error, "main", "test.o", 42);
    
    ASSERT_STR_EQ(error->symbol_name, "main");
    ASSERT_STR_EQ(error->file_name, "test.o");
    ASSERT_EQ(error->line_number, 42);
    
    linker_error_free(error);
}

TEST(linker_error_add_suggestions) {
    LinkerError* error = linker_error_create(LINKER_ERROR_UNDEFINED_SYMBOL, "Undefined symbol: mian");
    
    linker_error_add_suggestion(error, "main");
    linker_error_add_suggestion(error, "main_loop");
    
    ASSERT_EQ(error->suggestion_count, 2);
    ASSERT_STR_EQ(error->suggestions[0], "main");
    ASSERT_STR_EQ(error->suggestions[1], "main_loop");
    
    linker_error_free(error);
}

TEST(linker_error_add_related_symbols) {
    LinkerError* error = linker_error_create(LINKER_ERROR_DUPLICATE_SYMBOL, "Duplicate symbol: foo");
    
    linker_error_add_related(error, "foo (from a.o)");
    linker_error_add_related(error, "foo (from b.o)");
    
    ASSERT_EQ(error->related_count, 2);
    ASSERT_STR_EQ(error->related_symbols[0], "foo (from a.o)");
    ASSERT_STR_EQ(error->related_symbols[1], "foo (from b.o)");
    
    linker_error_free(error);
}

TEST(linker_error_format) {
    LinkerError* error = linker_error_create(LINKER_ERROR_UNDEFINED_SYMBOL, "Undefined symbol: mian");
    linker_error_add_context(error, "mian", "test.o", 10);
    linker_error_add_suggestion(error, "main");
    
    char* formatted = linker_error_format(error);
    
    ASSERT_NOT_NULL(formatted);
    ASSERT_TRUE(strstr(formatted, "Undefined symbol: mian") != nullptr);
    ASSERT_TRUE(strstr(formatted, "Symbol: mian") != nullptr);
    ASSERT_TRUE(strstr(formatted, "File: test.o") != nullptr);
    ASSERT_TRUE(strstr(formatted, "Did you mean:") != nullptr);
    ASSERT_TRUE(strstr(formatted, "main") != nullptr);
    
    free(formatted);
    linker_error_free(error);
}

// ============================================================================
// Test Symbol Resolution Reporting (6.2)
// ============================================================================

TEST(symbol_report_create_basic) {
    SymbolResolutionReport* report = symbol_report_create();
    
    ASSERT_NOT_NULL(report);
    ASSERT_EQ(report->symbol_count, 0);
    ASSERT_TRUE(report->capacity > 0);
    
    symbol_report_free(report);
}

TEST(symbol_report_add_symbols) {
    SymbolResolutionReport* report = symbol_report_create();
    
    symbol_report_add(report, "main", SYMBOL_SOURCE_OBJECT, "main.o");
    symbol_report_add(report, "printf", SYMBOL_SOURCE_SHARED_LIB, "libc.so");
    symbol_report_add(report, "helper", SYMBOL_SOURCE_ARCHIVE, "libutil.a");
    
    ASSERT_EQ(report->symbol_count, 3);
    ASSERT_STR_EQ(report->symbols[0].symbol_name, "main");
    ASSERT_EQ(report->symbols[0].source_type, SYMBOL_SOURCE_OBJECT);
    ASSERT_STR_EQ(report->symbols[1].symbol_name, "printf");
    ASSERT_EQ(report->symbols[1].source_type, SYMBOL_SOURCE_SHARED_LIB);
    
    symbol_report_free(report);
}

TEST(symbol_report_add_references) {
    SymbolResolutionReport* report = symbol_report_create();
    
    symbol_report_add(report, "foo", SYMBOL_SOURCE_OBJECT, "foo.o");
    symbol_report_add_reference(report, "foo", "main.o");
    symbol_report_add_reference(report, "foo", "util.o");
    
    ASSERT_EQ(report->symbols[0].reference_count, 2);
    ASSERT_STR_EQ(report->symbols[0].referenced_by[0], "main.o");
    ASSERT_STR_EQ(report->symbols[0].referenced_by[1], "util.o");
    
    symbol_report_free(report);
}

TEST(symbol_report_many_symbols) {
    SymbolResolutionReport* report = symbol_report_create();
    
    // Add more symbols than initial capacity to test expansion
    for (int i = 0; i < 300; i++) {
        char name[64];
        snprintf(name, sizeof(name), "symbol_%d", i);
        symbol_report_add(report, name, SYMBOL_SOURCE_OBJECT, "test.o");
    }
    
    ASSERT_EQ(report->symbol_count, 300);
    ASSERT_TRUE(report->capacity >= 300);
    
    symbol_report_free(report);
}

// ============================================================================
// Test Link Map Generation (6.3)
// ============================================================================

TEST(link_map_create_basic) {
    LinkMap* map = link_map_create("test.out");
    
    ASSERT_NOT_NULL(map);
    ASSERT_STR_EQ(map->output_file, "test.out");
    ASSERT_EQ(map->section_count, 0);
    ASSERT_EQ(map->symbol_count, 0);
    
    link_map_free(map);
}

TEST(link_map_add_sections) {
    LinkMap* map = link_map_create("test.out");
    
    link_map_add_section(map, ".text", 0x1000, 4096, "main.o");
    link_map_add_section(map, ".data", 0x2000, 1024, "main.o");
    link_map_add_section(map, ".bss", 0x3000, 512, "main.o");
    
    ASSERT_EQ(map->section_count, 3);
    ASSERT_STR_EQ(map->sections[0].section_name, ".text");
    ASSERT_EQ(map->sections[0].address, 0x1000);
    ASSERT_EQ(map->sections[0].size, 4096);
    
    link_map_free(map);
}

TEST(link_map_size_breakdown) {
    LinkMap* map = link_map_create("test.out");
    
    link_map_add_section(map, ".text", 0x1000, 8192, "main.o");
    link_map_add_section(map, ".data", 0x3000, 2048, "main.o");
    link_map_add_section(map, ".bss", 0x4000, 1024, "main.o");
    link_map_add_section(map, ".debug_info", 0x5000, 4096, "main.o");
    
    ASSERT_EQ(map->text_size, 8192);
    ASSERT_EQ(map->data_size, 2048);
    ASSERT_EQ(map->bss_size, 1024);
    ASSERT_EQ(map->debug_size, 4096);
    ASSERT_EQ(map->total_size, 15360);
    
    link_map_free(map);
}

TEST(link_map_add_symbols) {
    LinkMap* map = link_map_create("test.out");
    
    link_map_add_symbol(map, "main", 0x1000, 128, ".text", "main.o");
    link_map_add_symbol(map, "helper", 0x1080, 64, ".text", "util.o");
    
    ASSERT_EQ(map->symbol_count, 2);
    ASSERT_STR_EQ(map->symbols[0].symbol_name, "main");
    ASSERT_EQ(map->symbols[0].address, 0x1000);
    ASSERT_EQ(map->symbols[0].size, 128);
    
    link_map_free(map);
}

// ============================================================================
// Test Linker Statistics (6.5)
// ============================================================================

TEST(linker_stats_create_basic) {
    LinkerStatistics* stats = linker_stats_create();
    
    ASSERT_NOT_NULL(stats);
    ASSERT_EQ(stats->object_count, 0);
    ASSERT_EQ(stats->total_symbols, 0);
    
    linker_stats_free(stats);
}

TEST(linker_stats_add_objects) {
    LinkerStatistics* stats = linker_stats_create();
    
    linker_stats_add_object(stats, 1024);
    linker_stats_add_object(stats, 2048);
    linker_stats_add_object(stats, 4096);
    
    ASSERT_EQ(stats->object_count, 3);
    ASSERT_EQ(stats->input_size, 7168);
    
    linker_stats_free(stats);
}

TEST(linker_stats_add_symbols) {
    LinkerStatistics* stats = linker_stats_create();
    
    linker_stats_add_symbols(stats, 100, 20, 5);
    linker_stats_add_symbols(stats, 50, 10, 2);
    
    ASSERT_EQ(stats->defined_symbols, 150);
    ASSERT_EQ(stats->undefined_symbols, 30);
    ASSERT_EQ(stats->weak_symbols, 7);
    ASSERT_EQ(stats->total_symbols, 187);
    
    linker_stats_free(stats);
}

TEST(linker_stats_output_sizes) {
    LinkerStatistics* stats = linker_stats_create();
    
    linker_stats_set_output(stats, 16384);
    linker_stats_set_eliminated(stats, 2048);
    
    ASSERT_EQ(stats->output_size, 16384);
    ASSERT_EQ(stats->eliminated_size, 2048);
    
    linker_stats_free(stats);
}

// ============================================================================
// Test Warning System (6.7)
// ============================================================================

TEST(linker_warnings_create_basic) {
    LinkerWarningSystem* system = linker_warnings_create();
    
    ASSERT_NOT_NULL(system);
    ASSERT_EQ(system->warning_count, 0);
    
    // Check default warning settings
    ASSERT_TRUE(system->warn_duplicate);
    ASSERT_TRUE(system->warn_missing_path);
    ASSERT_TRUE(system->warn_arch_mismatch);
    ASSERT_FALSE(system->warn_unused);  // Off by default
    
    linker_warnings_free(system);
}

TEST(linker_warnings_add) {
    LinkerWarningSystem* system = linker_warnings_create();
    
    linker_warnings_add(system, LINKER_WARNING_DUPLICATE_SYMBOL, 
                       "Duplicate symbol detected", "test.o", "foo");
    
    ASSERT_EQ(system->warning_count, 1);
    ASSERT_EQ(system->warnings[0].type, LINKER_WARNING_DUPLICATE_SYMBOL);
    ASSERT_STR_EQ(system->warnings[0].message, "Duplicate symbol detected");
    ASSERT_STR_EQ(system->warnings[0].file_name, "test.o");
    ASSERT_STR_EQ(system->warnings[0].symbol_name, "foo");
    
    linker_warnings_free(system);
}

TEST(linker_warnings_filtering) {
    LinkerWarningSystem* system = linker_warnings_create();
    
    // Disable duplicate symbol warnings
    linker_warnings_enable(system, LINKER_WARNING_DUPLICATE_SYMBOL, false);
    
    // This warning should not be added
    linker_warnings_add(system, LINKER_WARNING_DUPLICATE_SYMBOL,
                       "Should not appear", "test.o", "foo");
    
    ASSERT_EQ(system->warning_count, 0);
    
    // Enable it and try again
    linker_warnings_enable(system, LINKER_WARNING_DUPLICATE_SYMBOL, true);
    linker_warnings_add(system, LINKER_WARNING_DUPLICATE_SYMBOL,
                       "Should appear", "test.o", "bar");
    
    ASSERT_EQ(system->warning_count, 1);
    
    linker_warnings_free(system);
}

TEST(linker_warnings_as_errors) {
    LinkerWarningSystem* system = linker_warnings_create();
    
    system->warnings_as_errors = true;
    
    linker_warnings_add(system, LINKER_WARNING_ARCH_MISMATCH,
                       "Architecture mismatch", "test.o", nullptr);
    
    ASSERT_TRUE(linker_warnings_has_errors(system));
    
    linker_warnings_free(system);
}

// ============================================================================
// Test Verbose Output (6.4)
// ============================================================================

TEST(linker_verbose_level) {
    linker_verbose_set_level(VERBOSE_LEVEL_DEBUG);
    ASSERT_EQ(linker_verbose_get_level(), VERBOSE_LEVEL_DEBUG);
    
    linker_verbose_set_level(VERBOSE_LEVEL_SILENT);
    ASSERT_EQ(linker_verbose_get_level(), VERBOSE_LEVEL_SILENT);
    
    linker_verbose_set_level(VERBOSE_LEVEL_NORMAL);
    ASSERT_EQ(linker_verbose_get_level(), VERBOSE_LEVEL_NORMAL);
}

// ============================================================================
// Test Debugging Tools (6.6)
// ============================================================================

TEST(symbol_trace_basic) {
    // Note: These functions expect a real NativeLinker, passing nullptr will return nullptr
    // This test just verifies the interface exists and handles nullptr gracefully
    SymbolTrace const* trace = linker_diagnostics_trace_symbol(nullptr, "test_symbol");

    ASSERT_NULL(trace);  // Should return nullptr for nullptr linker
    
    // No need to free since tt's nullptr
}

TEST(inclusion_reason_basic) {
    // Note: These functions expect a real NativeLinker, passing nullptr will return nullptr
    InclusionReason const* reason = linker_diagnostics_why_included(nullptr, "test.o");

    ASSERT_NULL(reason);  // Should return nullptr for nullptr linker
    
    // No need to free since it's nullptr
}

// ============================================================================
// Integration Tests
// ============================================================================

TEST(diagnostics_full_workflow) {
    // Create a full diagnostic report for a linking scenario
    SymbolResolutionReport* report = symbol_report_create();
    LinkerStatistics* stats = linker_stats_create();
    LinkerWarningSystem* warnings = linker_warnings_create();
    LinkMap* map = link_map_create("output.exe");
    
    // Simulate adding objects
    linker_stats_add_object(stats, 4096);
    linker_stats_add_object(stats, 8192);
    
    // Add symbols
    symbol_report_add(report, "main", SYMBOL_SOURCE_OBJECT, "main.o");
    symbol_report_add(report, "helper", SYMBOL_SOURCE_OBJECT, "util.o");
    symbol_report_add(report, "printf", SYMBOL_SOURCE_SHARED_LIB, "libc.so");
    
    linker_stats_add_symbols(stats, 3, 0, 0);
    
    // Add sections
    link_map_add_section(map, ".text", 0x1000, 4096, "combined");
    link_map_add_section(map, ".data", 0x2000, 1024, "combined");
    
    // Set output size
    linker_stats_set_output(stats, 5120);
    
    // Add warnings
    linker_warnings_add(warnings, LINKER_WARNING_EXCESSIVE_SIZE,
                       "Binary size is large", "output.exe", nullptr);
    
    // Verify all components work together
    ASSERT_EQ(report->symbol_count, 3);
    ASSERT_EQ(stats->object_count, 2);
    ASSERT_EQ(stats->output_size, 5120);
    ASSERT_EQ(map->section_count, 2);
    ASSERT_EQ(warnings->warning_count, 1);
    
    // Cleanup
    symbol_report_free(report);
    linker_stats_free(stats);
    linker_warnings_free(warnings);
    link_map_free(map);
}

// ============================================================================
// Test Runner
// ============================================================================

static void run_linker_error_tests(void) {
    // Enhanced Error Messages
    RUN_TEST(linker_error_create_basic);
    RUN_TEST(linker_error_add_context);
    RUN_TEST(linker_error_add_suggestions);
    RUN_TEST(linker_error_add_related_symbols);
    RUN_TEST(linker_error_format);
}

static void run_symbol_reporting_tests(void) {
    // Symbol Resolution Reporting
    RUN_TEST(symbol_report_create_basic);
    RUN_TEST(symbol_report_add_symbols);
    RUN_TEST(symbol_report_add_references);
    RUN_TEST(symbol_report_many_symbols);
    
    // Link Map Generation
    RUN_TEST(link_map_create_basic);
    RUN_TEST(link_map_add_sections);
    RUN_TEST(link_map_size_breakdown);
    RUN_TEST(link_map_add_symbols);
}

static void run_linker_stats_tests(void) {
    // Linker Statistics
    RUN_TEST(linker_stats_create_basic);
    RUN_TEST(linker_stats_add_objects);
    RUN_TEST(linker_stats_add_symbols);
    RUN_TEST(linker_stats_output_sizes);
}

static void run_linker_warning_tests(void) {
    // Warning System
    RUN_TEST(linker_warnings_create_basic);
    RUN_TEST(linker_warnings_add);
    RUN_TEST(linker_warnings_filtering);
    RUN_TEST(linker_warnings_as_errors);
}

static void run_linker_debug_tests(void) {
    // Verbose Output
    RUN_TEST(linker_verbose_level);
    
    // Debugging Tools
    RUN_TEST(symbol_trace_basic);
    RUN_TEST(inclusion_reason_basic);
}

int main(void) {
    printf("=== Linker Diagnostics Tests ===\n\n");
    run_linker_error_tests();
    run_symbol_reporting_tests();
    run_linker_stats_tests();
    run_linker_warning_tests();
    run_linker_debug_tests();
    // Integration
    RUN_TEST(diagnostics_full_workflow);
    
    printf("\n=== Results: %d passed, 0 failed ===\n", tests_passed);
    return 0;
}

#include <doctest/doctest.h>
#include "vj/linker_diagnostics.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>


// ============================================================================
// Test Enhanced Error Messages (6.1)
// ============================================================================

TEST_CASE("linker_error_create_basic") {
    LinkerError* error = linker_error_create(LINKER_ERROR_UNDEFINED_SYMBOL, "Undefined symbol: foo");
    
    do { REQUIRE(static_cast<bool>(((error) != nullptr))); } while (false);
    do { REQUIRE(static_cast<bool>(((error->type) == (LINKER_ERROR_UNDEFINED_SYMBOL)))); } while (false);
    do { REQUIRE(static_cast<bool>((std::strcmp((error->message), ("Undefined symbol: foo")) == 0))); } while (false);
    
    linker_error_free(error);
}

TEST_CASE("linker_error_add_context") {
    LinkerError* error = linker_error_create(LINKER_ERROR_UNDEFINED_SYMBOL, "Undefined symbol: main");
    
    linker_error_add_context(error, "main", "test.o", 42);
    
    do { REQUIRE(static_cast<bool>((std::strcmp((error->symbol_name), ("main")) == 0))); } while (false);
    do { REQUIRE(static_cast<bool>((std::strcmp((error->file_name), ("test.o")) == 0))); } while (false);
    do { REQUIRE(static_cast<bool>(((error->line_number) == (42)))); } while (false);
    
    linker_error_free(error);
}

TEST_CASE("linker_error_add_suggestions") {
    LinkerError* error = linker_error_create(LINKER_ERROR_UNDEFINED_SYMBOL, "Undefined symbol: mian");
    
    linker_error_add_suggestion(error, "main");
    linker_error_add_suggestion(error, "main_loop");
    
    do { REQUIRE(static_cast<bool>(((error->suggestion_count) == (2)))); } while (false);
    do { REQUIRE(static_cast<bool>((std::strcmp((error->suggestions[0]), ("main")) == 0))); } while (false);
    do { REQUIRE(static_cast<bool>((std::strcmp((error->suggestions[1]), ("main_loop")) == 0))); } while (false);
    
    linker_error_free(error);
}

TEST_CASE("linker_error_add_related_symbols") {
    LinkerError* error = linker_error_create(LINKER_ERROR_DUPLICATE_SYMBOL, "Duplicate symbol: foo");
    
    linker_error_add_related(error, "foo (from a.o)");
    linker_error_add_related(error, "foo (from b.o)");
    
    do { REQUIRE(static_cast<bool>(((error->related_count) == (2)))); } while (false);
    do { REQUIRE(static_cast<bool>((std::strcmp((error->related_symbols[0]), ("foo (from a.o)")) == 0))); } while (false);
    do { REQUIRE(static_cast<bool>((std::strcmp((error->related_symbols[1]), ("foo (from b.o)")) == 0))); } while (false);
    
    linker_error_free(error);
}

TEST_CASE("linker_error_format") {
    LinkerError* error = linker_error_create(LINKER_ERROR_UNDEFINED_SYMBOL, "Undefined symbol: mian");
    linker_error_add_context(error, "mian", "test.o", 10);
    linker_error_add_suggestion(error, "main");
    
    char* formatted = linker_error_format(error);
    
    do { REQUIRE(static_cast<bool>(((formatted) != nullptr))); } while (false);
    do { REQUIRE(static_cast<bool>((strstr(formatted, "Undefined symbol: mian") != nullptr))); } while (false);
    do { REQUIRE(static_cast<bool>((strstr(formatted, "Symbol: mian") != nullptr))); } while (false);
    do { REQUIRE(static_cast<bool>((strstr(formatted, "File: test.o") != nullptr))); } while (false);
    do { REQUIRE(static_cast<bool>((strstr(formatted, "Did you mean:") != nullptr))); } while (false);
    do { REQUIRE(static_cast<bool>((strstr(formatted, "main") != nullptr))); } while (false);
    
    free(formatted);
    linker_error_free(error);
}

// ============================================================================
// Test Symbol Resolution Reporting (6.2)
// ============================================================================

TEST_CASE("symbol_report_create_basic") {
    SymbolResolutionReport* report = symbol_report_create();
    
    do { REQUIRE(static_cast<bool>(((report) != nullptr))); } while (false);
    do { REQUIRE(static_cast<bool>(((report->symbol_count) == (0)))); } while (false);
    do { REQUIRE(static_cast<bool>((report->capacity > 0))); } while (false);
    
    symbol_report_free(report);
}

TEST_CASE("symbol_report_add_symbols") {
    SymbolResolutionReport* report = symbol_report_create();
    
    symbol_report_add(report, "main", SYMBOL_SOURCE_OBJECT, "main.o");
    symbol_report_add(report, "printf", SYMBOL_SOURCE_SHARED_LIB, "libc.so");
    symbol_report_add(report, "helper", SYMBOL_SOURCE_ARCHIVE, "libutil.a");
    
    do { REQUIRE(static_cast<bool>(((report->symbol_count) == (3)))); } while (false);
    do { REQUIRE(static_cast<bool>((std::strcmp((report->symbols[0].symbol_name), ("main")) == 0))); } while (false);
    do { REQUIRE(static_cast<bool>(((report->symbols[0].source_type) == (SYMBOL_SOURCE_OBJECT)))); } while (false);
    do { REQUIRE(static_cast<bool>((std::strcmp((report->symbols[1].symbol_name), ("printf")) == 0))); } while (false);
    do { REQUIRE(static_cast<bool>(((report->symbols[1].source_type) == (SYMBOL_SOURCE_SHARED_LIB)))); } while (false);
    
    symbol_report_free(report);
}

TEST_CASE("symbol_report_add_references") {
    SymbolResolutionReport* report = symbol_report_create();
    
    symbol_report_add(report, "foo", SYMBOL_SOURCE_OBJECT, "foo.o");
    symbol_report_add_reference(report, "foo", "main.o");
    symbol_report_add_reference(report, "foo", "util.o");
    
    do { REQUIRE(static_cast<bool>(((report->symbols[0].reference_count) == (2)))); } while (false);
    do { REQUIRE(static_cast<bool>((std::strcmp((report->symbols[0].referenced_by[0]), ("main.o")) == 0))); } while (false);
    do { REQUIRE(static_cast<bool>((std::strcmp((report->symbols[0].referenced_by[1]), ("util.o")) == 0))); } while (false);
    
    symbol_report_free(report);
}

TEST_CASE("symbol_report_many_symbols") {
    SymbolResolutionReport* report = symbol_report_create();
    
    // Add more symbols than initial capacity to test expansion
    for (int i = 0; i < 300; i++) {
        char name[64];
        snprintf(name, sizeof(name), "symbol_%d", i);
        symbol_report_add(report, name, SYMBOL_SOURCE_OBJECT, "test.o");
    }
    
    do { REQUIRE(static_cast<bool>(((report->symbol_count) == (300)))); } while (false);
    do { REQUIRE(static_cast<bool>((report->capacity >= 300))); } while (false);
    
    symbol_report_free(report);
}

// ============================================================================
// Test Link Map Generation (6.3)
// ============================================================================

TEST_CASE("link_map_create_basic") {
    LinkMap* map = link_map_create("test.out");
    
    do { REQUIRE(static_cast<bool>(((map) != nullptr))); } while (false);
    do { REQUIRE(static_cast<bool>((std::strcmp((map->output_file), ("test.out")) == 0))); } while (false);
    do { REQUIRE(static_cast<bool>(((map->section_count) == (0)))); } while (false);
    do { REQUIRE(static_cast<bool>(((map->symbol_count) == (0)))); } while (false);
    
    link_map_free(map);
}

TEST_CASE("link_map_add_sections") {
    LinkMap* map = link_map_create("test.out");
    
    link_map_add_section(map, ".text", 0x1000, 4096, "main.o");
    link_map_add_section(map, ".data", 0x2000, 1024, "main.o");
    link_map_add_section(map, ".bss", 0x3000, 512, "main.o");
    
    do { REQUIRE(static_cast<bool>(((map->section_count) == (3)))); } while (false);
    do { REQUIRE(static_cast<bool>((std::strcmp((map->sections[0].section_name), (".text")) == 0))); } while (false);
    do { REQUIRE(static_cast<bool>(((map->sections[0].address) == (0x1000)))); } while (false);
    do { REQUIRE(static_cast<bool>(((map->sections[0].size) == (4096)))); } while (false);
    
    link_map_free(map);
}

TEST_CASE("link_map_size_breakdown") {
    LinkMap* map = link_map_create("test.out");
    
    link_map_add_section(map, ".text", 0x1000, 8192, "main.o");
    link_map_add_section(map, ".data", 0x3000, 2048, "main.o");
    link_map_add_section(map, ".bss", 0x4000, 1024, "main.o");
    link_map_add_section(map, ".debug_info", 0x5000, 4096, "main.o");
    
    do { REQUIRE(static_cast<bool>(((map->text_size) == (8192)))); } while (false);
    do { REQUIRE(static_cast<bool>(((map->data_size) == (2048)))); } while (false);
    do { REQUIRE(static_cast<bool>(((map->bss_size) == (1024)))); } while (false);
    do { REQUIRE(static_cast<bool>(((map->debug_size) == (4096)))); } while (false);
    do { REQUIRE(static_cast<bool>(((map->total_size) == (15360)))); } while (false);
    
    link_map_free(map);
}

TEST_CASE("link_map_add_symbols") {
    LinkMap* map = link_map_create("test.out");
    
    link_map_add_symbol(map, "main", 0x1000, 128, ".text", "main.o");
    link_map_add_symbol(map, "helper", 0x1080, 64, ".text", "util.o");
    
    do { REQUIRE(static_cast<bool>(((map->symbol_count) == (2)))); } while (false);
    do { REQUIRE(static_cast<bool>((std::strcmp((map->symbols[0].symbol_name), ("main")) == 0))); } while (false);
    do { REQUIRE(static_cast<bool>(((map->symbols[0].address) == (0x1000)))); } while (false);
    do { REQUIRE(static_cast<bool>(((map->symbols[0].size) == (128)))); } while (false);
    
    link_map_free(map);
}

// ============================================================================
// Test Linker Statistics (6.5)
// ============================================================================

TEST_CASE("linker_stats_create_basic") {
    LinkerStatistics* stats = linker_stats_create();
    
    do { REQUIRE(static_cast<bool>(((stats) != nullptr))); } while (false);
    do { REQUIRE(static_cast<bool>(((stats->object_count) == (0)))); } while (false);
    do { REQUIRE(static_cast<bool>(((stats->total_symbols) == (0)))); } while (false);
    
    linker_stats_free(stats);
}

TEST_CASE("linker_stats_add_objects") {
    LinkerStatistics* stats = linker_stats_create();
    
    linker_stats_add_object(stats, 1024);
    linker_stats_add_object(stats, 2048);
    linker_stats_add_object(stats, 4096);
    
    do { REQUIRE(static_cast<bool>(((stats->object_count) == (3)))); } while (false);
    do { REQUIRE(static_cast<bool>(((stats->input_size) == (7168)))); } while (false);
    
    linker_stats_free(stats);
}

TEST_CASE("linker_stats_add_symbols") {
    LinkerStatistics* stats = linker_stats_create();
    
    linker_stats_add_symbols(stats, 100, 20, 5);
    linker_stats_add_symbols(stats, 50, 10, 2);
    
    do { REQUIRE(static_cast<bool>(((stats->defined_symbols) == (150)))); } while (false);
    do { REQUIRE(static_cast<bool>(((stats->undefined_symbols) == (30)))); } while (false);
    do { REQUIRE(static_cast<bool>(((stats->weak_symbols) == (7)))); } while (false);
    do { REQUIRE(static_cast<bool>(((stats->total_symbols) == (187)))); } while (false);
    
    linker_stats_free(stats);
}

TEST_CASE("linker_stats_output_sizes") {
    LinkerStatistics* stats = linker_stats_create();
    
    linker_stats_set_output(stats, 16384);
    linker_stats_set_eliminated(stats, 2048);
    
    do { REQUIRE(static_cast<bool>(((stats->output_size) == (16384)))); } while (false);
    do { REQUIRE(static_cast<bool>(((stats->eliminated_size) == (2048)))); } while (false);
    
    linker_stats_free(stats);
}

// ============================================================================
// Test Warning System (6.7)
// ============================================================================

TEST_CASE("linker_warnings_create_basic") {
    LinkerWarningSystem* system = linker_warnings_create();
    
    do { REQUIRE(static_cast<bool>(((system) != nullptr))); } while (false);
    do { REQUIRE(static_cast<bool>(((system->warning_count) == (0)))); } while (false);
    
    // Check default warning settings
    do { REQUIRE(static_cast<bool>((system->warn_duplicate))); } while (false);
    do { REQUIRE(static_cast<bool>((system->warn_missing_path))); } while (false);
    do { REQUIRE(static_cast<bool>((system->warn_arch_mismatch))); } while (false);
    do { REQUIRE(static_cast<bool>((!(system->warn_unused)))); } while (false);  // Off by default
    
    linker_warnings_free(system);
}

TEST_CASE("linker_warnings_add") {
    LinkerWarningSystem* system = linker_warnings_create();
    
    linker_warnings_add(system, LINKER_WARNING_DUPLICATE_SYMBOL, 
                       "Duplicate symbol detected", "test.o", "foo");
    
    do { REQUIRE(static_cast<bool>(((system->warning_count) == (1)))); } while (false);
    do { REQUIRE(static_cast<bool>(((system->warnings[0].type) == (LINKER_WARNING_DUPLICATE_SYMBOL)))); } while (false);
    do { REQUIRE(static_cast<bool>((std::strcmp((system->warnings[0].message), ("Duplicate symbol detected")) == 0))); } while (false);
    do { REQUIRE(static_cast<bool>((std::strcmp((system->warnings[0].file_name), ("test.o")) == 0))); } while (false);
    do { REQUIRE(static_cast<bool>((std::strcmp((system->warnings[0].symbol_name), ("foo")) == 0))); } while (false);
    
    linker_warnings_free(system);
}

TEST_CASE("linker_warnings_filtering") {
    LinkerWarningSystem* system = linker_warnings_create();
    
    // Disable duplicate symbol warnings
    linker_warnings_enable(system, LINKER_WARNING_DUPLICATE_SYMBOL, false);
    
    // This warning should not be added
    linker_warnings_add(system, LINKER_WARNING_DUPLICATE_SYMBOL,
                       "Should not appear", "test.o", "foo");
    
    do { REQUIRE(static_cast<bool>(((system->warning_count) == (0)))); } while (false);
    
    // Enable it and try again
    linker_warnings_enable(system, LINKER_WARNING_DUPLICATE_SYMBOL, true);
    linker_warnings_add(system, LINKER_WARNING_DUPLICATE_SYMBOL,
                       "Should appear", "test.o", "bar");
    
    do { REQUIRE(static_cast<bool>(((system->warning_count) == (1)))); } while (false);
    
    linker_warnings_free(system);
}

TEST_CASE("linker_warnings_as_errors") {
    LinkerWarningSystem* system = linker_warnings_create();
    
    system->warnings_as_errors = true;
    
    linker_warnings_add(system, LINKER_WARNING_ARCH_MISMATCH,
                       "Architecture mismatch", "test.o", nullptr);
    
    do { REQUIRE(static_cast<bool>((linker_warnings_has_errors(system)))); } while (false);
    
    linker_warnings_free(system);
}

// ============================================================================
// Test Verbose Output (6.4)
// ============================================================================

TEST_CASE("linker_verbose_level") {
    linker_verbose_set_level(VERBOSE_LEVEL_DEBUG);
    do { REQUIRE(static_cast<bool>(((linker_verbose_get_level()) == (VERBOSE_LEVEL_DEBUG)))); } while (false);
    
    linker_verbose_set_level(VERBOSE_LEVEL_SILENT);
    do { REQUIRE(static_cast<bool>(((linker_verbose_get_level()) == (VERBOSE_LEVEL_SILENT)))); } while (false);
    
    linker_verbose_set_level(VERBOSE_LEVEL_NORMAL);
    do { REQUIRE(static_cast<bool>(((linker_verbose_get_level()) == (VERBOSE_LEVEL_NORMAL)))); } while (false);
}

// ============================================================================
// Test Debugging Tools (6.6)
// ============================================================================

TEST_CASE("symbol_trace_basic") {
    // Note: These functions expect a real NativeLinker, passing nullptr will return nullptr
    // This test just verifies the interface exists and handles nullptr gracefully
    SymbolTrace const* trace = linker_diagnostics_trace_symbol(nullptr, "test_symbol");

    do { REQUIRE(static_cast<bool>(((trace) == nullptr))); } while (false);  // Should return nullptr for nullptr linker
    
    // No need to free since tt's nullptr
}

TEST_CASE("inclusion_reason_basic") {
    // Note: These functions expect a real NativeLinker, passing nullptr will return nullptr
    InclusionReason const* reason = linker_diagnostics_why_included(nullptr, "test.o");

    do { REQUIRE(static_cast<bool>(((reason) == nullptr))); } while (false);  // Should return nullptr for nullptr linker
    
    // No need to free since it's nullptr
}

// ============================================================================
// Integration Tests
// ============================================================================

TEST_CASE("diagnostics_full_workflow") {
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
    do { REQUIRE(static_cast<bool>(((report->symbol_count) == (3)))); } while (false);
    do { REQUIRE(static_cast<bool>(((stats->object_count) == (2)))); } while (false);
    do { REQUIRE(static_cast<bool>(((stats->output_size) == (5120)))); } while (false);
    do { REQUIRE(static_cast<bool>(((map->section_count) == (2)))); } while (false);
    do { REQUIRE(static_cast<bool>(((warnings->warning_count) == (1)))); } while (false);
    
    // Cleanup
    symbol_report_free(report);
    linker_stats_free(stats);
    linker_warnings_free(warnings);
    link_map_free(map);
}

// ============================================================================
// Test Runner
// ============================================================================


/**
 * @file linker_diagnostics.h
 * @brief Linker Diagnostics and Reporting
 * 
 * Comprehensive diagnostics for the native linker including enhanced error messages,
 * symbol resolution tracking, link maps, and statistics.
 */

#ifndef VJ_LINKER_DIAGNOSTICS_HPP
#define VJ_LINKER_DIAGNOSTICS_HPP

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>

// Forward declaration
struct NativeLinker;

// ============================================================================
// Enhanced Error Messages (6.1)
// ============================================================================

enum LinkerErrorType {
    LINKER_ERROR_UNDEFINED_SYMBOL,
    LINKER_ERROR_DUPLICATE_SYMBOL,
    LINKER_ERROR_FILE_NOT_FOUND,
    LINKER_ERROR_FORMAT_MISMATCH,
    LINKER_ERROR_ARCH_MISMATCH,
    LINKER_ERROR_RELOCATION_ERROR,
    LINKER_ERROR_CIRCULAR_DEPENDENCY,
    LINKER_ERROR_LIBRARY_NOT_FOUND,
    LINKER_ERROR_UNKNOWN,
};

struct LinkerError {
    LinkerErrorType type;
    char* message;
    char* symbol_name;
    char* file_name;
    char* referenced_from;
    int line_number;
    
    // Suggestions
    char** suggestions;
    size_t suggestion_count;
    
    // Related symbols (for context)
    char** related_symbols;
    size_t related_count;
};

// Create enhanced error with context
LinkerError* linker_error_create(LinkerErrorType type, const char* message);
void linker_error_add_context(LinkerError* error, const char* symbol, const char* file, int line);
void linker_error_add_suggestion(LinkerError* error, const char* suggestion);
void linker_error_add_related(LinkerError* error, const char* related_symbol);
void linker_error_free(LinkerError* error);

// Format error message with suggestions
char* linker_error_format(const LinkerError* error);

// ============================================================================
// Symbol Resolution Reporting (6.2)
// ============================================================================

enum SymbolSourceType {
    SYMBOL_SOURCE_OBJECT,
    SYMBOL_SOURCE_ARCHIVE,
    SYMBOL_SOURCE_SHARED_LIB,
    SYMBOL_SOURCE_WEAK_DEFAULT,
};

struct SymbolInfo {
    char* symbol_name;
    SymbolSourceType source_type;
    char* source_file;
    char* archive_member;  // If from archive
    uint64_t address;
    uint64_t size;
    bool is_weak;
    bool is_defined;
    
    // Reference chain (what pulled this in)
    char** referenced_by;
    size_t reference_count;
};

struct SymbolResolutionReport {
    SymbolInfo* symbols;
    size_t symbol_count;
    size_t capacity;
};

SymbolResolutionReport* symbol_report_create(void);
void symbol_report_add(SymbolResolutionReport* report, const char* symbol, 
                       SymbolSourceType source, const char* file);
void symbol_report_add_reference(SymbolResolutionReport* report, 
                                 const char* symbol, const char* referenced_by);
void symbol_report_print(const SymbolResolutionReport* report);
void symbol_report_free(SymbolResolutionReport* report);

// ============================================================================
// Link Map Generation (6.3)
// ============================================================================

struct LinkMapSection {
    char* section_name;
    uint64_t address;
    uint64_t size;
    char* file_source;
};

struct LinkMapSymbol {
    char* symbol_name;
    uint64_t address;
    uint64_t size;
    char* section;
    char* file_source;
};

struct LinkMap {
    char* output_file;
    uint64_t total_size;
    time_t timestamp;
    
    // Sections
    LinkMapSection* sections;
    size_t section_count;
    
    // Symbols
    LinkMapSymbol* symbols;
    size_t symbol_count;
    
    // Size breakdown
    uint64_t text_size;
    uint64_t data_size;
    uint64_t bss_size;
    uint64_t debug_size;
};

LinkMap* link_map_create(const char* output_file);
void link_map_add_section(LinkMap* map, const char* name, uint64_t addr, uint64_t size, const char* source);
void link_map_add_symbol(LinkMap* map, const char* name, uint64_t addr, uint64_t size, 
                         const char* section, const char* source);
void link_map_write(const LinkMap* map, const char* filename);
void link_map_print_summary(const LinkMap* map);
void link_map_free(LinkMap* map);

// ============================================================================
// Linker Statistics (6.5)
// ============================================================================

struct LinkerStatistics {
    // Timing
    double total_time;
    double read_time;
    double resolve_time;
    double link_time;
    double write_time;
    
    // Counts
    size_t object_count;
    size_t archive_count;
    size_t total_symbols;
    size_t defined_symbols;
    size_t undefined_symbols;
    size_t weak_symbols;
    
    // Sizes
    uint64_t input_size;
    uint64_t output_size;
    uint64_t eliminated_size;  // From dead code elimination
    
    // Memory
    size_t peak_memory;
};

LinkerStatistics* linker_stats_create(void);
void linker_stats_start_timer(LinkerStatistics* stats);
void linker_stats_mark_phase(LinkerStatistics* stats, const char* phase);
void linker_stats_add_object(LinkerStatistics* stats, uint64_t size);
void linker_stats_add_symbols(LinkerStatistics* stats, size_t defined, size_t undefined, size_t weak);
void linker_stats_set_output(LinkerStatistics* stats, uint64_t size);
void linker_stats_set_eliminated(LinkerStatistics* stats, uint64_t size);
void linker_stats_print(const LinkerStatistics* stats);
void linker_stats_free(LinkerStatistics* stats);

// ============================================================================
// Warning System (6.7)
// ============================================================================

enum LinkerWarningType {
    LINKER_WARNING_DUPLICATE_SYMBOL,
    LINKER_WARNING_MISSING_LIBRARY_PATH,
    LINKER_WARNING_ARCH_MISMATCH,
    LINKER_WARNING_EXCESSIVE_SIZE,
    LINKER_WARNING_UNUSED_SYMBOL,
    LINKER_WARNING_WEAK_OVERRIDE,
    LINKER_WARNING_DEPRECATED_FLAG,
};

struct LinkerWarning {
    LinkerWarningType type;
    char* message;
    char* file_name;
    char* symbol_name;
    bool enabled;
};

struct LinkerWarningSystem {
    LinkerWarning* warnings;
    size_t warning_count;
    size_t capacity;
    
    // Warning control flags
    bool warn_duplicate;
    bool warn_missing_path;
    bool warn_arch_mismatch;
    bool warn_excessive_size;
    bool warn_unused;
    bool warn_weak;
    bool warn_deprecated;
    bool warnings_as_errors;
};

LinkerWarningSystem* linker_warnings_create(void);
void linker_warnings_enable(LinkerWarningSystem* system, LinkerWarningType type, bool enable);
void linker_warnings_add(LinkerWarningSystem* system, LinkerWarningType type, 
                         const char* message, const char* file, const char* symbol);
void linker_warnings_print(const LinkerWarningSystem* system);
bool linker_warnings_has_errors(const LinkerWarningSystem* system);
void linker_warnings_free(LinkerWarningSystem* system);

// ============================================================================
// Verbose Output (6.4)
// ============================================================================

enum VerboseLevel {
    VERBOSE_LEVEL_SILENT = 0,
    VERBOSE_LEVEL_NORMAL = 1,
    VERBOSE_LEVEL_VERBOSE = 2,
    VERBOSE_LEVEL_DEBUG = 3,
};

void linker_verbose_set_level(VerboseLevel level);
VerboseLevel linker_verbose_get_level(void);
void linker_verbose_log(VerboseLevel level, const char* format, ...);

// ============================================================================
// Debugging Tools (6.6)
// ============================================================================

// Unsupported compatibility entry point. The bundled LLD path does not retain
// symbol-resolution records; this function emits an explicit diagnostic and
// never writes a synthetic report.
void linker_diagnostics_dump_symbols(NativeLinker* linker, const char* filename);

// Unsupported compatibility entry point. Returns nullptr until a real linker
// resolution-recording data source exists.
struct SymbolTrace {
    char* symbol;
    char** resolution_chain;
    size_t chain_length;
};

SymbolTrace* linker_diagnostics_trace_symbol(NativeLinker* linker, const char* symbol);
void symbol_trace_free(SymbolTrace* trace);

// Unsupported compatibility entry point. Returns nullptr until the linker
// retains real archive-inclusion provenance.
struct InclusionReason {
    char* file;
    char** required_symbols;
    size_t symbol_count;
    char** referenced_by;
    size_t reference_count;
};

InclusionReason* linker_diagnostics_why_included(NativeLinker* linker, const char* file);
void inclusion_reason_free(InclusionReason* reason);

// ============================================================================
// Integration with NativeLinker
// ============================================================================

// Add diagnostics to linker
void linker_enable_diagnostics(NativeLinker* linker, bool enable);
void linker_set_verbose_level(NativeLinker* linker, VerboseLevel level);
void linker_enable_warnings(NativeLinker* linker, bool enable);
void linker_set_warnings_as_errors(NativeLinker* linker, bool enable);

// Get diagnostics after linking
SymbolResolutionReport* linker_get_symbol_report(NativeLinker* linker);
LinkMap* linker_get_link_map(NativeLinker* linker);
LinkerStatistics* linker_get_statistics(NativeLinker* linker);
LinkerWarningSystem* linker_get_warnings(NativeLinker* linker);

#endif // VJ_LINKER_DIAGNOSTICS_H

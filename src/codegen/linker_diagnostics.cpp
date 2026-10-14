/**
 * @file linker_diagnostics.cpp
 * @brief Linker Diagnostics Implementation
 */

#include <cstdint>
#include "../utils/vj_alloc.hpp"
#include "vj/linker_diagnostics.hpp"
#include "vj/native_codegen.hpp"
#include "vj/linker_diagnostics_impl.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdarg>
#include <ctime>
#include <new>
#include <vector>

// Global verbose level
static VerboseLevel g_verbose_level = VERBOSE_LEVEL_NORMAL;

#define linker_error_create linker_error_create_impl
#define linker_error_add_context linker_error_add_context_impl
#define linker_error_add_suggestion linker_error_add_suggestion_impl
#define linker_error_add_related linker_error_add_related_impl
#define linker_error_format linker_error_format_impl
#define linker_error_free linker_error_free_impl
#define symbol_report_create symbol_report_create_impl
#define symbol_report_add symbol_report_add_impl
#define symbol_report_add_reference symbol_report_add_reference_impl
#define symbol_report_print symbol_report_print_impl
#define symbol_report_free symbol_report_free_impl
#define link_map_create link_map_create_impl
#define link_map_add_section link_map_add_section_impl
#define link_map_add_symbol link_map_add_symbol_impl
#define link_map_write link_map_write_impl
#define link_map_print_summary link_map_print_summary_impl
#define link_map_free link_map_free_impl
#define linker_stats_create linker_stats_create_impl
#define linker_stats_start_timer linker_stats_start_timer_impl
#define linker_stats_mark_phase linker_stats_mark_phase_impl
#define linker_stats_add_object linker_stats_add_object_impl
#define linker_stats_add_symbols linker_stats_add_symbols_impl
#define linker_stats_set_output linker_stats_set_output_impl
#define linker_stats_set_eliminated linker_stats_set_eliminated_impl
#define linker_stats_print linker_stats_print_impl
#define linker_stats_free linker_stats_free_impl
#define linker_warnings_create linker_warnings_create_impl
#define linker_warnings_enable linker_warnings_enable_impl
#define linker_warnings_add linker_warnings_add_impl
#define linker_warnings_print linker_warnings_print_impl
#define linker_warnings_has_errors linker_warnings_has_errors_impl
#define linker_warnings_free linker_warnings_free_impl
#define linker_verbose_set_level linker_verbose_set_level_impl
#define linker_verbose_get_level linker_verbose_get_level_impl
#define linker_verbose_log linker_verbose_log_impl
#define linker_diagnostics_dump_symbols linker_diagnostics_dump_symbols_impl
#define linker_diagnostics_trace_symbol linker_diagnostics_trace_symbol_impl
#define symbol_trace_free symbol_trace_free_impl
#define linker_diagnostics_why_included linker_diagnostics_why_included_impl
#define inclusion_reason_free inclusion_reason_free_impl

namespace vj::codegen {

struct LinkerErrorStorage {
    std::vector<char*> suggestions;
    std::vector<char*> related_symbols;

    ~LinkerErrorStorage() {
        for (char* suggestion : suggestions) {
            vj_heap_free(suggestion);
        }
        for (char* related_symbol : related_symbols) {
            vj_heap_free(related_symbol);
        }
    }
};

struct SymbolResolutionStorage {
    std::vector<SymbolInfo> symbols;
    std::vector<std::vector<char*>> references;

    ~SymbolResolutionStorage() {
        for (size_t i = 0; i < symbols.size(); ++i) {
            SymbolInfo& symbol = symbols[i];
            vj_heap_free(symbol.symbol_name);
            vj_heap_free(symbol.source_file);
            vj_heap_free(symbol.archive_member);
            for (char* reference : references[i]) {
                vj_heap_free(reference);
            }
        }
    }
};

struct LinkMapStorage {
    std::vector<LinkMapSection> sections;
    std::vector<LinkMapSymbol> symbols;

    ~LinkMapStorage() {
        for (LinkMapSection& section : sections) {
            vj_heap_free(section.section_name);
            vj_heap_free(section.file_source);
        }
        for (LinkMapSymbol& symbol : symbols) {
            vj_heap_free(symbol.symbol_name);
            vj_heap_free(symbol.section);
            vj_heap_free(symbol.file_source);
        }
    }
};

struct LinkerWarningStorage {
    std::vector<LinkerWarning> warnings;

    ~LinkerWarningStorage() {
        for (LinkerWarning& warning : warnings) {
            vj_heap_free(warning.message);
            vj_heap_free(warning.file_name);
            vj_heap_free(warning.symbol_name);
        }
    }
};

static LinkerErrorStorage* linker_error_storage(LinkerError* error) {
    return reinterpret_cast<LinkerErrorStorage*>(error + 1);
}

static void sync_linker_error_views(LinkerError* error) {
    LinkerErrorStorage* storage = linker_error_storage(error);
    error->suggestions = storage->suggestions.data();
    error->suggestion_count = storage->suggestions.size();
    error->related_symbols = storage->related_symbols.data();
    error->related_count = storage->related_symbols.size();
}

static SymbolResolutionStorage* symbol_resolution_storage(SymbolResolutionReport* report) {
    return reinterpret_cast<SymbolResolutionStorage*>(report + 1);
}

static void sync_symbol_resolution_views(SymbolResolutionReport* report) {
    SymbolResolutionStorage* storage = symbol_resolution_storage(report);
    for (size_t i = 0; i < storage->symbols.size(); ++i) {
        SymbolInfo& symbol = storage->symbols[i];
        symbol.referenced_by = storage->references[i].data();
        symbol.reference_count = storage->references[i].size();
    }
    report->symbols = storage->symbols.data();
    report->symbol_count = storage->symbols.size();
    report->capacity = storage->symbols.capacity();
}

static LinkMapStorage* link_map_storage(LinkMap* map) {
    return reinterpret_cast<LinkMapStorage*>(map + 1);
}

static void sync_link_map_views(LinkMap* map) {
    LinkMapStorage* storage = link_map_storage(map);
    map->sections = storage->sections.data();
    map->section_count = storage->sections.size();
    map->symbols = storage->symbols.data();
    map->symbol_count = storage->symbols.size();
}

static LinkerWarningStorage* linker_warning_storage(LinkerWarningSystem* system) {
    return reinterpret_cast<LinkerWarningStorage*>(system + 1);
}

static void sync_linker_warning_views(LinkerWarningSystem* system) {
    LinkerWarningStorage* storage = linker_warning_storage(system);
    system->warnings = storage->warnings.data();
    system->warning_count = storage->warnings.size();
    system->capacity = storage->warnings.capacity();
}

// ============================================================================
// Helper Functions
// ============================================================================

static char* string_duplicate(const char* str) {
    if (!str) return nullptr;
    return vj_heap_strdup(str);
}

// ============================================================================
// Enhanced Error Messages (6.1)
// ============================================================================

LinkerError* linker_error_create(LinkerErrorType type, const char* message) {
    void* raw = vj_heap_calloc(1, sizeof(LinkerError) + sizeof(LinkerErrorStorage));
    if (!raw) return nullptr;

    LinkerError* error = static_cast<LinkerError*>(raw);
    new (linker_error_storage(error)) LinkerErrorStorage{};
    error->type = type;
    error->message = string_duplicate(message);
    return error;
}

void linker_error_add_context(LinkerError* error, const char* symbol, const char* file, int line) {
    if (!error) return;
    if (symbol) error->symbol_name = string_duplicate(symbol);
    if (file) error->file_name = string_duplicate(file);
    error->line_number = line;
}

void linker_error_add_suggestion(LinkerError* error, const char* suggestion) {
    if (!error || !suggestion) return;

    LinkerErrorStorage* storage = linker_error_storage(error);
    storage->suggestions.push_back(string_duplicate(suggestion));
    sync_linker_error_views(error);
}

void linker_error_add_related(LinkerError* error, const char* related_symbol) {
    if (!error || !related_symbol) return;

    LinkerErrorStorage* storage = linker_error_storage(error);
    storage->related_symbols.push_back(string_duplicate(related_symbol));
    sync_linker_error_views(error);
}

char* linker_error_format(const LinkerError* error) {
    if (!error) return nullptr;
    
    char* buffer = (char*)vj_heap_alloc(4096);
    int offset = 0;
    
    // Main error message
    offset += snprintf(buffer + offset, 4096 - offset, "Linker error: %s\n", error->message);
    
    // Context
    if (error->symbol_name) {
        offset += snprintf(buffer + offset, 4096 - offset, 
                          "  Symbol: %s\n", error->symbol_name);
    }
    if (error->file_name) {
        offset += snprintf(buffer + offset, 4096 - offset,
                          "  File: %s", error->file_name);
        if (error->line_number > 0) {
            offset += snprintf(buffer + offset, 4096 - offset, " (line %d)", error->line_number);
        }
        offset += snprintf(buffer + offset, 4096 - offset, "\n");
    }
    if (error->referenced_from) {
        offset += snprintf(buffer + offset, 4096 - offset,
                          "  Referenced from: %s\n", error->referenced_from);
    }
    
    // Suggestions
    if (error->suggestion_count > 0) {
        offset += snprintf(buffer + offset, 4096 - offset, "\nDid you mean:\n");
        for (size_t i = 0; i < error->suggestion_count; i++) {
            offset += snprintf(buffer + offset, 4096 - offset,
                              "  - %s\n", error->suggestions[i]);
        }
    }
    
    // Related symbols
    if (error->related_count > 0) {
        offset += snprintf(buffer + offset, 4096 - offset, "\nAvailable symbols:\n");
        for (size_t i = 0; i < error->related_count && i < 10; i++) {
            offset += snprintf(buffer + offset, 4096 - offset,
                              "  - %s\n", error->related_symbols[i]);
        }
        if (error->related_count > 10) {
            snprintf(buffer + offset, 4096 - offset,
                     "  ... and %zu more\n", error->related_count - 10);
        }
    }
    
    return buffer;
}

void linker_error_free(LinkerError* error) {
    if (!error) return;
    
    vj_heap_free(error->message);
    vj_heap_free(error->symbol_name);
    vj_heap_free(error->file_name);
    vj_heap_free(error->referenced_from);
    
    linker_error_storage(error)->~LinkerErrorStorage();
    vj_heap_free(error);
}

// ============================================================================
// Symbol Resolution Reporting (6.2)
// ============================================================================

SymbolResolutionReport* symbol_report_create(void) {
    void* raw = vj_heap_calloc(1, sizeof(SymbolResolutionReport) + sizeof(SymbolResolutionStorage));
    if (!raw) return nullptr;

    SymbolResolutionReport* report = static_cast<SymbolResolutionReport*>(raw);
    auto* storage = new (symbol_resolution_storage(report)) SymbolResolutionStorage{};
    storage->symbols.reserve(256);
    storage->references.reserve(256);
    sync_symbol_resolution_views(report);
    return report;
}

void symbol_report_add(SymbolResolutionReport* report, const char* symbol,
                       SymbolSourceType source, const char* file) {
    if (!report) return;
    
    SymbolResolutionStorage* storage = symbol_resolution_storage(report);
    storage->symbols.push_back(SymbolInfo{});
    storage->references.emplace_back();
    SymbolInfo* info = &storage->symbols.back();
    info->symbol_name = string_duplicate(symbol);
    info->source_type = source;
    info->source_file = string_duplicate(file);
    info->is_defined = true;
    sync_symbol_resolution_views(report);
}

void symbol_report_add_reference(SymbolResolutionReport* report,
                                 const char* symbol, const char* referenced_by) {
    if (!report || !symbol) return;
    
    // Find the symbol
    SymbolResolutionStorage* storage = symbol_resolution_storage(report);
    for (size_t i = 0; i < storage->symbols.size(); i++) {
        if (strcmp(storage->symbols[i].symbol_name, symbol) == 0) {
            storage->references[i].push_back(string_duplicate(referenced_by));
            sync_symbol_resolution_views(report);
            return;
        }
    }
}

void symbol_report_print(const SymbolResolutionReport* report) {
    if (!report) return;
    
    printf("\n=== Symbol Resolution Report ===\n\n");
    printf("Total symbols: %zu\n\n", report->symbol_count);
    
    // Group by source type
    size_t from_objects = 0;
    size_t from_archives = 0;
    size_t from_shared = 0;
    size_t weak = 0;
    for (size_t i = 0; i < report->symbol_count; i++) {
        switch (report->symbols[i].source_type) {
            case SYMBOL_SOURCE_OBJECT: from_objects++; break;
            case SYMBOL_SOURCE_ARCHIVE: from_archives++; break;
            case SYMBOL_SOURCE_SHARED_LIB: from_shared++; break;
            case SYMBOL_SOURCE_WEAK_DEFAULT: weak++; break;
        }
    }
    
    printf("Sources:\n");
    printf("  From object files: %zu\n", from_objects);
    printf("  From archives: %zu\n", from_archives);
    printf("  From shared libraries: %zu\n", from_shared);
    printf("  Weak symbols: %zu\n", weak);
    printf("\n");
    
    // Show archive details
    if (from_archives > 0) {
        printf("Archive members pulled in:\n");
        for (size_t i = 0; i < report->symbol_count; i++) {
            const SymbolInfo* info = &report->symbols[i];
            if (info->source_type == SYMBOL_SOURCE_ARCHIVE && info->archive_member) {
                printf("  %s from %s\n", info->archive_member, info->source_file);
                if (info->reference_count > 0) {
                    printf("    Required by: %s\n", info->referenced_by[0]);
                }
            }
        }
        printf("\n");
    }
}

void symbol_report_free(SymbolResolutionReport* report) {
    if (!report) return;

    symbol_resolution_storage(report)->~SymbolResolutionStorage();
    vj_heap_free(report);
}

// ============================================================================
// Link Map Generation (6.3)
// ============================================================================

LinkMap* link_map_create(const char* output_file) {
    void* raw = vj_heap_calloc(1, sizeof(LinkMap) + sizeof(LinkMapStorage));
    if (!raw) return nullptr;

    LinkMap* map = static_cast<LinkMap*>(raw);
    new (link_map_storage(map)) LinkMapStorage{};
    map->output_file = string_duplicate(output_file);
    map->timestamp = time(nullptr);
    return map;
}

void link_map_add_section(LinkMap* map, const char* name, uint64_t addr, uint64_t size, const char* source) {
    if (!map) return;
    
    LinkMapStorage* storage = link_map_storage(map);
    storage->sections.push_back(LinkMapSection{});
    LinkMapSection* section = &storage->sections.back();
    section->section_name = string_duplicate(name);
    section->address = addr;
    section->size = size;
    section->file_source = string_duplicate(source);
    sync_link_map_views(map);
    
    // Update size breakdown
    if (strstr(name, "text") || strstr(name, "code")) {
        map->text_size += size;
    } else if (strstr(name, "data") || strstr(name, "rodata")) {
        map->data_size += size;
    } else if (strstr(name, "bss")) {
        map->bss_size += size;
    } else if (strstr(name, "debug")) {
        map->debug_size += size;
    }
    
    map->total_size += size;
}

void link_map_add_symbol(LinkMap* map, const char* name, uint64_t addr, uint64_t size,
                         const char* section, const char* source) {
    if (!map) return;
    
    LinkMapStorage* storage = link_map_storage(map);
    storage->symbols.push_back(LinkMapSymbol{});
    LinkMapSymbol* symbol = &storage->symbols.back();
    symbol->symbol_name = string_duplicate(name);
    symbol->address = addr;
    symbol->size = size;
    symbol->section = string_duplicate(section);
    symbol->file_source = string_duplicate(source);
    sync_link_map_views(map);
}

void link_map_write(const LinkMap* map, const char* filename) {
    if (!map || !filename) return;
    
    FILE* f = fopen(filename, "w");
    if (!f) return;
    
    fprintf(f, "=== Link Map ===\n\n");
    fprintf(f, "Output: %s\n", map->output_file);
    char timestamp[32] = {};
#ifdef _WIN32
    ctime_s(timestamp, sizeof(timestamp), &map->timestamp);
#else
    ctime_r(&map->timestamp, timestamp); // NOLINT(misc-include-cleaner): POSIX thread-safe API
#endif
    fprintf(f, "Generated: %s", timestamp);
    fprintf(f, "Total size: %llu bytes (%.2f KB)\n\n", 
            (unsigned long long)map->total_size,
            static_cast<double>(map->total_size) / 1024.0);
    
    // Size breakdown
    fprintf(f, "Size Breakdown:\n");
    fprintf(f, "  .text:  %8llu bytes (%.1f%%)\n", 
            (unsigned long long)map->text_size,
            (static_cast<double>(map->text_size) * 100.0) /
                static_cast<double>(map->total_size));
    fprintf(f, "  .data:  %8llu bytes (%.1f%%)\n",
            (unsigned long long)map->data_size,
            (static_cast<double>(map->data_size) * 100.0) /
                static_cast<double>(map->total_size));
    fprintf(f, "  .bss:   %8llu bytes (%.1f%%)\n",
            (unsigned long long)map->bss_size,
            (static_cast<double>(map->bss_size) * 100.0) /
                static_cast<double>(map->total_size));
    if (map->debug_size > 0) {
        fprintf(f, "  .debug: %8llu bytes (%.1f%%)\n",
                (unsigned long long)map->debug_size,
                (static_cast<double>(map->debug_size) * 100.0) /
                    static_cast<double>(map->total_size));
    }
    fprintf(f, "\n");
    
    // Sections
    fprintf(f, "Sections (%zu):\n", map->section_count);
    fprintf(f, "%-30s %16s %12s %s\n", "Name", "Address", "Size", "Source");
    fprintf(f, "%s\n", "--------------------------------------------------------------------------------");
    for (size_t i = 0; i < map->section_count; i++) {
        const LinkMapSection* sec = &map->sections[i];
        fprintf(f, "%-30s 0x%014llx %10llu  %s\n",
                sec->section_name,
                (unsigned long long)sec->address,
                (unsigned long long)sec->size,
                sec->file_source ? sec->file_source : "");
    }
    fprintf(f, "\n");
    
    // Symbols (sample - top 100)
    size_t const symbol_limit = map->symbol_count < 100 ? map->symbol_count : 100;
    fprintf(f, "Symbols (showing %zu of %zu):\n", symbol_limit, map->symbol_count);
    fprintf(f, "%-40s %16s %12s %s\n", "Name", "Address", "Size", "Section");
    fprintf(f, "%s\n", "--------------------------------------------------------------------------------");
    for (size_t i = 0; i < symbol_limit; i++) {
        const LinkMapSymbol* sym = &map->symbols[i];
        fprintf(f, "%-40s 0x%014llx %10llu  %s\n",
                sym->symbol_name,
                (unsigned long long)sym->address,
                (unsigned long long)sym->size,
                sym->section ? sym->section : "");
    }
    
    fclose(f);
}

void link_map_print_summary(const LinkMap* map) {
    if (!map) return;
    
    printf("\n=== Link Map Summary ===\n\n");
    printf("Output: %s\n", map->output_file);
    printf("Total size: %llu bytes (%.2f KB)\n\n",
           (unsigned long long)map->total_size,
           static_cast<double>(map->total_size) / 1024.0);
    
    printf("Breakdown:\n");
    printf("  Code:  %8llu bytes (%.1f%%)\n",
           (unsigned long long)map->text_size,
           (static_cast<double>(map->text_size) * 100.0) /
               static_cast<double>(map->total_size));
    printf("  Data:  %8llu bytes (%.1f%%)\n",
           (unsigned long long)map->data_size,
           (static_cast<double>(map->data_size) * 100.0) /
               static_cast<double>(map->total_size));
    printf("  BSS:   %8llu bytes (%.1f%%)\n",
           (unsigned long long)map->bss_size,
           (static_cast<double>(map->bss_size) * 100.0) /
               static_cast<double>(map->total_size));
    if (map->debug_size > 0) {
        printf("  Debug: %8llu bytes (%.1f%%)\n",
               (unsigned long long)map->debug_size,
               (static_cast<double>(map->debug_size) * 100.0) /
                   static_cast<double>(map->total_size));
    }
    printf("\n");
    printf("Sections: %zu\n", map->section_count);
    printf("Symbols:  %zu\n", map->symbol_count);
    printf("\n");
}

void link_map_free(LinkMap* map) {
    if (!map) return;
    
    vj_heap_free(map->output_file);

    link_map_storage(map)->~LinkMapStorage();
    vj_heap_free(map);
}

// ============================================================================
// Linker Statistics (6.5)
// ============================================================================

LinkerStatistics* linker_stats_create(void) {
    LinkerStatistics* stats = (LinkerStatistics*)vj_heap_calloc(1, sizeof(LinkerStatistics));
    return stats;
}

void linker_stats_start_timer(LinkerStatistics* stats) {
    if (!stats) return;
    // Store start time (implementation specific)
}

void linker_stats_mark_phase(LinkerStatistics* stats, const char* phase_name) {
    if (!stats) return;
    (void)phase_name;
    // Record phase timing
}

void linker_stats_add_object(LinkerStatistics* stats, uint64_t size) {
    if (!stats) return;
    stats->object_count++;
    stats->input_size += size;
}

void linker_stats_add_symbols(LinkerStatistics* stats, size_t defined, size_t undefined, size_t weak) {
    if (!stats) return;
    stats->defined_symbols += defined;
    stats->undefined_symbols += undefined;
    stats->weak_symbols += weak;
    stats->total_symbols = stats->defined_symbols + stats->undefined_symbols + stats->weak_symbols;
}

void linker_stats_set_output(LinkerStatistics* stats, uint64_t size) {
    if (!stats) return;
    stats->output_size = size;
}

void linker_stats_set_eliminated(LinkerStatistics* stats, uint64_t size) {
    if (!stats) return;
    stats->eliminated_size = size;
}

void linker_stats_print(const LinkerStatistics* stats) {
    if (!stats) return;
    
    printf("\n=== Linker Statistics ===\n\n");
    
    printf("Timing:\n");
    printf("  Total time:   %.2f ms\n", stats->total_time);
    if (stats->read_time > 0) {
        printf("  Read time:    %.2f ms (%.1f%%)\n", stats->read_time,
               (stats->read_time / stats->total_time) * 100.0);
    }
    if (stats->resolve_time > 0) {
        printf("  Resolve time: %.2f ms (%.1f%%)\n", stats->resolve_time,
               (stats->resolve_time / stats->total_time) * 100.0);
    }
    if (stats->link_time > 0) {
        printf("  Link time:    %.2f ms (%.1f%%)\n", stats->link_time,
               (stats->link_time / stats->total_time) * 100.0);
    }
    printf("\n");
    
    printf("Inputs:\n");
    printf("  Objects:  %zu\n", stats->object_count);
    printf("  Archives: %zu\n", stats->archive_count);
    printf("  Input size: %llu bytes (%.2f KB)\n",
           (unsigned long long)stats->input_size,
           static_cast<double>(stats->input_size) / 1024.0);
    printf("\n");
    
    printf("Symbols:\n");
    printf("  Total:     %zu\n", stats->total_symbols);
    printf("  Defined:   %zu\n", stats->defined_symbols);
    printf("  Undefined: %zu\n", stats->undefined_symbols);
    printf("  Weak:      %zu\n", stats->weak_symbols);
    printf("\n");
    
    printf("Output:\n");
    printf("  Output size: %llu bytes (%.2f KB)\n",
           (unsigned long long)stats->output_size,
           static_cast<double>(stats->output_size) / 1024.0);
    if (stats->eliminated_size > 0) {
        printf("  Eliminated:  %llu bytes (%.2f KB)\n",
               (unsigned long long)stats->eliminated_size,
               static_cast<double>(stats->eliminated_size) / 1024.0);
    }
    printf("\n");
}

void linker_stats_free(LinkerStatistics* stats) {
    vj_heap_free(stats);
}

// ============================================================================
// Warning System (6.7)
// ============================================================================

LinkerWarningSystem* linker_warnings_create(void) {
    void* raw = vj_heap_calloc(1, sizeof(LinkerWarningSystem) + sizeof(LinkerWarningStorage));
    if (!raw) return nullptr;

    LinkerWarningSystem* system = static_cast<LinkerWarningSystem*>(raw);
    auto* storage = new (linker_warning_storage(system)) LinkerWarningStorage{};
    storage->warnings.reserve(64);
    sync_linker_warning_views(system);
    
    // Enable all warnings by default
    system->warn_duplicate = true;
    system->warn_missing_path = true;
    system->warn_arch_mismatch = true;
    system->warn_excessive_size = true;
    system->warn_unused = false;  // Off by default (too verbose)
    system->warn_weak = true;
    system->warn_deprecated = true;
    
    return system;
}

void linker_warnings_enable(LinkerWarningSystem* system, LinkerWarningType type, bool enable) {
    if (!system) return;
    
    switch (type) {
        case LINKER_WARNING_DUPLICATE_SYMBOL: system->warn_duplicate = enable; break;
        case LINKER_WARNING_MISSING_LIBRARY_PATH: system->warn_missing_path = enable; break;
        case LINKER_WARNING_ARCH_MISMATCH: system->warn_arch_mismatch = enable; break;
        case LINKER_WARNING_EXCESSIVE_SIZE: system->warn_excessive_size = enable; break;
        case LINKER_WARNING_UNUSED_SYMBOL: system->warn_unused = enable; break;
        case LINKER_WARNING_WEAK_OVERRIDE: system->warn_weak = enable; break;
        case LINKER_WARNING_DEPRECATED_FLAG: system->warn_deprecated = enable; break;
    }
}

void linker_warnings_add(LinkerWarningSystem* system, LinkerWarningType type,
                         const char* message, const char* file, const char* symbol) {
    if (!system) return;
    
    // Check if this warning type is enabled
    bool enabled = true;
    switch (type) {
        case LINKER_WARNING_DUPLICATE_SYMBOL: enabled = system->warn_duplicate; break;
        case LINKER_WARNING_MISSING_LIBRARY_PATH: enabled = system->warn_missing_path; break;
        case LINKER_WARNING_ARCH_MISMATCH: enabled = system->warn_arch_mismatch; break;
        case LINKER_WARNING_EXCESSIVE_SIZE: enabled = system->warn_excessive_size; break;
        case LINKER_WARNING_UNUSED_SYMBOL: enabled = system->warn_unused; break;
        case LINKER_WARNING_WEAK_OVERRIDE: enabled = system->warn_weak; break;
        case LINKER_WARNING_DEPRECATED_FLAG: enabled = system->warn_deprecated; break;
    }
    
    if (!enabled) return;
    
    LinkerWarningStorage* storage = linker_warning_storage(system);
    storage->warnings.push_back(LinkerWarning{});
    LinkerWarning* warning = &storage->warnings.back();
    warning->type = type;
    warning->message = string_duplicate(message);
    warning->file_name = string_duplicate(file);
    warning->symbol_name = string_duplicate(symbol);
    warning->enabled = enabled;
    
    sync_linker_warning_views(system);
}

void linker_warnings_print(const LinkerWarningSystem* system) {
    if (!system || system->warning_count == 0) return;
    
    printf("\n=== Linker Warnings (%zu) ===\n\n", system->warning_count);
    
    for (size_t i = 0; i < system->warning_count; i++) {
        const LinkerWarning* warning = &system->warnings[i];
        
        printf("Warning: %s\n", warning->message);
        if (warning->file_name) {
            printf("  File: %s\n", warning->file_name);
        }
        if (warning->symbol_name) {
            printf("  Symbol: %s\n", warning->symbol_name);
        }
        printf("\n");
    }
}

bool linker_warnings_has_errors(const LinkerWarningSystem* system) {
    return (system != nullptr) && system->warnings_as_errors && system->warning_count > 0;
}

void linker_warnings_free(LinkerWarningSystem* system) {
    if (!system) return;

    linker_warning_storage(system)->~LinkerWarningStorage();
    vj_heap_free(system);
}

// ============================================================================
// Verbose Output (6.4)
// ============================================================================

void linker_verbose_set_level(VerboseLevel level) {
    g_verbose_level = level;
}

VerboseLevel linker_verbose_get_level(void) {
    return g_verbose_level;
}

void linker_verbose_log(VerboseLevel level, const char* format, ...) {
    if (level > g_verbose_level) return;
    
    va_list args;
    va_start(args, format);
    
    const char* prefix;
    switch (level) {
        case VERBOSE_LEVEL_SILENT: prefix = ""; break;
        case VERBOSE_LEVEL_NORMAL: prefix = "[LINK] "; break;
        case VERBOSE_LEVEL_VERBOSE: prefix = "[LINK:V] "; break;
        case VERBOSE_LEVEL_DEBUG: prefix = "[LINK:D] "; break;
    }
    
    printf("%s", prefix);
    vprintf(format, args);
    printf("\n");
    
    va_end(args);
}

// ============================================================================
// Debugging Tools (6.6)
// ============================================================================

void linker_diagnostics_dump_symbols(NativeLinker* linker, const char* filename) {
    (void)linker;
    (void)filename;
    fprintf(stderr,
            "VJ native linker symbol dumps are unavailable: the bundled LLD path does not retain symbol-resolution records.\n");
}

SymbolTrace* linker_diagnostics_trace_symbol(NativeLinker* linker, const char* symbol) {
    (void)linker;
    (void)symbol;
    return nullptr;
}

void symbol_trace_free(SymbolTrace* trace) {
    if (!trace) return;
    
    vj_heap_free(trace->symbol);
    for (size_t i = 0; i < trace->chain_length; i++) {
        vj_heap_free(trace->resolution_chain[i]);
    }
    vj_heap_free(trace->resolution_chain);
    vj_heap_free(trace);
}

InclusionReason* linker_diagnostics_why_included(NativeLinker* linker, const char* file) {
    (void)linker;
    (void)file;
    return nullptr;
}

void inclusion_reason_free(InclusionReason* reason) {
    if (!reason) return;
    
    vj_heap_free(reason->file);
    for (size_t i = 0; i < reason->symbol_count; i++) {
        vj_heap_free(reason->required_symbols[i]);
    }
    vj_heap_free(reason->required_symbols);
    for (size_t i = 0; i < reason->reference_count; i++) {
        vj_heap_free(reason->referenced_by[i]);
    }
    vj_heap_free(reason->referenced_by);
    vj_heap_free(reason);
}

} // namespace vj::codegen

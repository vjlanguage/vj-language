#pragma once

#include "vj/linker_diagnostics.hpp"

namespace vj::codegen {

LinkerError* linker_error_create_impl(LinkerErrorType type, const char* message);
void linker_error_add_context_impl(LinkerError* error, const char* symbol, const char* file, int line);
void linker_error_add_suggestion_impl(LinkerError* error, const char* suggestion);
void linker_error_add_related_impl(LinkerError* error, const char* related_symbol);
char* linker_error_format_impl(const LinkerError* error);
void linker_error_free_impl(LinkerError* error);

SymbolResolutionReport* symbol_report_create_impl(void);
void symbol_report_add_impl(SymbolResolutionReport* report, const char* symbol, SymbolSourceType source, const char* file);
void symbol_report_add_reference_impl(SymbolResolutionReport* report, const char* symbol, const char* referenced_by);
void symbol_report_print_impl(const SymbolResolutionReport* report);
void symbol_report_free_impl(SymbolResolutionReport* report);

LinkMap* link_map_create_impl(const char* output_file);
void link_map_add_section_impl(LinkMap* map, const char* name, uint64_t addr, uint64_t size, const char* source);
void link_map_add_symbol_impl(LinkMap* map, const char* name, uint64_t addr, uint64_t size, const char* section, const char* source);
void link_map_write_impl(const LinkMap* map, const char* filename);
void link_map_print_summary_impl(const LinkMap* map);
void link_map_free_impl(LinkMap* map);

LinkerStatistics* linker_stats_create_impl(void);
void linker_stats_start_timer_impl(LinkerStatistics* stats);
void linker_stats_mark_phase_impl(LinkerStatistics* stats, const char* phase);
void linker_stats_add_object_impl(LinkerStatistics* stats, uint64_t size);
void linker_stats_add_symbols_impl(LinkerStatistics* stats, size_t defined, size_t undefined, size_t weak);
void linker_stats_set_output_impl(LinkerStatistics* stats, uint64_t size);
void linker_stats_set_eliminated_impl(LinkerStatistics* stats, uint64_t size);
void linker_stats_print_impl(const LinkerStatistics* stats);
void linker_stats_free_impl(LinkerStatistics* stats);

LinkerWarningSystem* linker_warnings_create_impl(void);
void linker_warnings_enable_impl(LinkerWarningSystem* system, LinkerWarningType type, bool enable);
void linker_warnings_add_impl(LinkerWarningSystem* system, LinkerWarningType type, const char* message, const char* file, const char* symbol);
void linker_warnings_print_impl(const LinkerWarningSystem* system);
bool linker_warnings_has_errors_impl(const LinkerWarningSystem* system);
void linker_warnings_free_impl(LinkerWarningSystem* system);

void linker_verbose_set_level_impl(VerboseLevel level);
VerboseLevel linker_verbose_get_level_impl(void);
void linker_verbose_log_impl(VerboseLevel level, const char* format, ...);

void linker_diagnostics_dump_symbols_impl(NativeLinker* linker, const char* filename);
SymbolTrace* linker_diagnostics_trace_symbol_impl(NativeLinker* linker, const char* symbol);
void symbol_trace_free_impl(SymbolTrace* trace);
InclusionReason* linker_diagnostics_why_included_impl(NativeLinker* linker, const char* file);
void inclusion_reason_free_impl(InclusionReason* reason);

} // namespace vj::codegen

/**
 * @file linker_diagnostics_interop.cpp
 * @brief C ABI facade for the C++20 linker diagnostics implementation.
 */

#include "vj/linker_diagnostics.hpp"
#include "vj/linker_diagnostics_impl.hpp"

#define VJ_LINKER_DIAGNOSTICS_FACADE(ret, name, args, call) \
    ret name args { return vj::codegen::name##_impl call; }

VJ_LINKER_DIAGNOSTICS_FACADE(LinkerError*, linker_error_create, (LinkerErrorType type, const char* message), (type, message))
VJ_LINKER_DIAGNOSTICS_FACADE(void, linker_error_add_context, (LinkerError* error, const char* symbol, const char* file, int line), (error, symbol, file, line))
VJ_LINKER_DIAGNOSTICS_FACADE(void, linker_error_add_suggestion, (LinkerError* error, const char* suggestion), (error, suggestion))
VJ_LINKER_DIAGNOSTICS_FACADE(void, linker_error_add_related, (LinkerError* error, const char* related_symbol), (error, related_symbol))
VJ_LINKER_DIAGNOSTICS_FACADE(char*, linker_error_format, (const LinkerError* error), (error))
VJ_LINKER_DIAGNOSTICS_FACADE(void, linker_error_free, (LinkerError* error), (error))
VJ_LINKER_DIAGNOSTICS_FACADE(SymbolResolutionReport*, symbol_report_create, (void), ())
VJ_LINKER_DIAGNOSTICS_FACADE(void, symbol_report_add, (SymbolResolutionReport* report, const char* symbol, SymbolSourceType source, const char* file), (report, symbol, source, file))
VJ_LINKER_DIAGNOSTICS_FACADE(void, symbol_report_add_reference, (SymbolResolutionReport* report, const char* symbol, const char* referenced_by), (report, symbol, referenced_by))
VJ_LINKER_DIAGNOSTICS_FACADE(void, symbol_report_print, (const SymbolResolutionReport* report), (report))
VJ_LINKER_DIAGNOSTICS_FACADE(void, symbol_report_free, (SymbolResolutionReport* report), (report))
VJ_LINKER_DIAGNOSTICS_FACADE(LinkMap*, link_map_create, (const char* output_file), (output_file))
VJ_LINKER_DIAGNOSTICS_FACADE(void, link_map_add_section, (LinkMap* map, const char* name, uint64_t addr, uint64_t size, const char* source), (map, name, addr, size, source))
VJ_LINKER_DIAGNOSTICS_FACADE(void, link_map_add_symbol, (LinkMap* map, const char* name, uint64_t addr, uint64_t size, const char* section, const char* source), (map, name, addr, size, section, source))
VJ_LINKER_DIAGNOSTICS_FACADE(void, link_map_write, (const LinkMap* map, const char* filename), (map, filename))
VJ_LINKER_DIAGNOSTICS_FACADE(void, link_map_print_summary, (const LinkMap* map), (map))
VJ_LINKER_DIAGNOSTICS_FACADE(void, link_map_free, (LinkMap* map), (map))
VJ_LINKER_DIAGNOSTICS_FACADE(LinkerStatistics*, linker_stats_create, (void), ())
VJ_LINKER_DIAGNOSTICS_FACADE(void, linker_stats_start_timer, (LinkerStatistics* stats), (stats))
VJ_LINKER_DIAGNOSTICS_FACADE(void, linker_stats_mark_phase, (LinkerStatistics* stats, const char* phase), (stats, phase))
VJ_LINKER_DIAGNOSTICS_FACADE(void, linker_stats_add_object, (LinkerStatistics* stats, uint64_t size), (stats, size))
VJ_LINKER_DIAGNOSTICS_FACADE(void, linker_stats_add_symbols, (LinkerStatistics* stats, size_t defined, size_t undefined, size_t weak), (stats, defined, undefined, weak))
VJ_LINKER_DIAGNOSTICS_FACADE(void, linker_stats_set_output, (LinkerStatistics* stats, uint64_t size), (stats, size))
VJ_LINKER_DIAGNOSTICS_FACADE(void, linker_stats_set_eliminated, (LinkerStatistics* stats, uint64_t size), (stats, size))
VJ_LINKER_DIAGNOSTICS_FACADE(void, linker_stats_print, (const LinkerStatistics* stats), (stats))
VJ_LINKER_DIAGNOSTICS_FACADE(void, linker_stats_free, (LinkerStatistics* stats), (stats))
VJ_LINKER_DIAGNOSTICS_FACADE(LinkerWarningSystem*, linker_warnings_create, (void), ())
VJ_LINKER_DIAGNOSTICS_FACADE(void, linker_warnings_enable, (LinkerWarningSystem* system, LinkerWarningType type, bool enable), (system, type, enable))
VJ_LINKER_DIAGNOSTICS_FACADE(void, linker_warnings_add, (LinkerWarningSystem* system, LinkerWarningType type, const char* message, const char* file, const char* symbol), (system, type, message, file, symbol))
VJ_LINKER_DIAGNOSTICS_FACADE(void, linker_warnings_print, (const LinkerWarningSystem* system), (system))
VJ_LINKER_DIAGNOSTICS_FACADE(bool, linker_warnings_has_errors, (const LinkerWarningSystem* system), (system))
VJ_LINKER_DIAGNOSTICS_FACADE(void, linker_warnings_free, (LinkerWarningSystem* system), (system))
VJ_LINKER_DIAGNOSTICS_FACADE(void, linker_verbose_set_level, (VerboseLevel level), (level))
VJ_LINKER_DIAGNOSTICS_FACADE(VerboseLevel, linker_verbose_get_level, (void), ())
VJ_LINKER_DIAGNOSTICS_FACADE(void, linker_diagnostics_dump_symbols, (NativeLinker* linker, const char* filename), (linker, filename))
VJ_LINKER_DIAGNOSTICS_FACADE(SymbolTrace*, linker_diagnostics_trace_symbol, (NativeLinker* linker, const char* symbol), (linker, symbol))
VJ_LINKER_DIAGNOSTICS_FACADE(void, symbol_trace_free, (SymbolTrace* trace), (trace))
VJ_LINKER_DIAGNOSTICS_FACADE(InclusionReason*, linker_diagnostics_why_included, (NativeLinker* linker, const char* file), (linker, file))
VJ_LINKER_DIAGNOSTICS_FACADE(void, inclusion_reason_free, (InclusionReason* reason), (reason))

#undef VJ_LINKER_DIAGNOSTICS_FACADE

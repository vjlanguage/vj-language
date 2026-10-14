#pragma once

#include <cstdarg>

#include "vj/linter.hpp"

namespace vj::semantic {

VjLinter* vj_linter_create_impl(void);
VjLinter* vj_linter_create_with_config_impl(const VjLintConfig* config);
void vj_linter_destroy_impl(VjLinter* linter);
bool vj_linter_load_config_impl(VjLinter* linter, const char* path);
VjLintConfig vj_linter_default_config_impl(void);
bool vj_linter_register_rule_impl(VjLinter* linter, const VjLintRule* rule);
void vj_linter_enable_rule_impl(VjLinter* linter, VjLintRuleId rule_id, VjLintSeverity severity);
void vj_linter_disable_rule_impl(VjLinter* linter, VjLintRuleId rule_id);
const VjLintRule* vj_linter_get_rule_impl(const VjLinter* linter, VjLintRuleId rule_id);
const VjLintRule** vj_linter_get_rules_impl(const VjLinter* linter, size_t* count);
VjLintDiagnostic* vj_linter_check_impl(VjLinter* linter, ASTProgram* program, const char* file_path,
                                       const char* source, SymbolTable* symbols);
VjLintDiagnostic* vj_linter_check_source_impl(VjLinter* linter, const char* source,
                                              size_t source_size, const char* file_path);
VjLintDiagnostic* vj_linter_check_file_impl(VjLinter* linter, const char* file_path);
VjLintDiagnostic* vj_linter_check_files_impl(VjLinter* linter, const char** file_paths,
                                             size_t file_count);
VjLintSummary vj_linter_get_summary_impl(const VjLinter* linter);
void vj_linter_clear_impl(VjLinter* linter);
char* vj_linter_apply_fixes_impl(VjLinter* linter, const char* source, size_t source_size,
                                 VjLintDiagnostic* diagnostics, size_t* out_size);
bool vj_linter_fix_file_impl(VjLinter* linter, const char* file_path,
                             VjLintDiagnostic* diagnostics);
void vj_lint_report_impl_v(VjLintContext* ctx, VjLintRuleId rule_id, VjLintSeverity severity,
                           Location location, const char* message, va_list args);
void vj_lint_report_impl(VjLintContext* ctx, VjLintRuleId rule_id, VjLintSeverity severity,
                        Location location, const char* message, ...);
void vj_lint_report_with_fix_impl(VjLintContext* ctx, VjLintRuleId rule_id,
                                  VjLintSeverity severity, Location location,
                                  const char* message, const VjLintFix* fix);
VjLintTextEdit vj_lint_make_edit_impl(VjLintContext* ctx, size_t start, size_t end,
                                      const char* text);
VjLintFix* vj_lint_make_fix_impl(VjLintContext* ctx, const char* description,
                                 VjLintTextEdit* edits, size_t edit_count);
size_t vj_linter_format_diagnostics_impl(VjLintDiagnostic* diagnostics, VjLintOutputFormat format,
                                         char* buffer, size_t buffer_size);
void vj_linter_print_diagnostics_impl(VjLintDiagnostic* diagnostics, VjLintOutputFormat format,
                                     bool use_color);
const char* vj_lint_rule_name_impl(VjLintRuleId rule_id);
const char* vj_lint_severity_name_impl(VjLintSeverity severity);
const char* vj_lint_category_name_impl(VjLintCategory category);
bool vj_lint_check_naming_impl(const char* name, VjLintRuleId convention);
void vj_linter_free_diagnostics_impl(VjLintDiagnostic* diagnostics);

}  // namespace vj::semantic

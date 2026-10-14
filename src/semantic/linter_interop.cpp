#include <cstdarg>

#include "vj/linter.hpp"
#include "vj/linter_impl.hpp"

VjLinter* vj_linter_create(void) { return vj::semantic::vj_linter_create_impl(); }
VjLinter* vj_linter_create_with_config(const VjLintConfig* config) {
    return vj::semantic::vj_linter_create_with_config_impl(config);
}
void vj_linter_destroy(VjLinter* linter) { vj::semantic::vj_linter_destroy_impl(linter); }
bool vj_linter_load_config(VjLinter* linter, const char* path) {
    return vj::semantic::vj_linter_load_config_impl(linter, path);
}
VjLintConfig vj_linter_default_config(void) {
    return vj::semantic::vj_linter_default_config_impl();
}
bool vj_linter_register_rule(VjLinter* linter, const VjLintRule* rule) {
    return vj::semantic::vj_linter_register_rule_impl(linter, rule);
}
void vj_linter_enable_rule(VjLinter* linter, VjLintRuleId rule_id, VjLintSeverity severity) {
    vj::semantic::vj_linter_enable_rule_impl(linter, rule_id, severity);
}
void vj_linter_disable_rule(VjLinter* linter, VjLintRuleId rule_id) {
    vj::semantic::vj_linter_disable_rule_impl(linter, rule_id);
}
const VjLintRule* vj_linter_get_rule(const VjLinter* linter, VjLintRuleId rule_id) {
    return vj::semantic::vj_linter_get_rule_impl(linter, rule_id);
}
const VjLintRule** vj_linter_get_rules(const VjLinter* linter, size_t* count) {
    return vj::semantic::vj_linter_get_rules_impl(linter, count);
}
VjLintDiagnostic* vj_linter_check(VjLinter* linter, ASTProgram* program, const char* file_path,
                                  const char* source, SymbolTable* symbols) {
    return vj::semantic::vj_linter_check_impl(linter, program, file_path, source, symbols);
}
VjLintDiagnostic* vj_linter_check_source(VjLinter* linter, const char* source, size_t source_size,
                                         const char* file_path) {
    return vj::semantic::vj_linter_check_source_impl(linter, source, source_size, file_path);
}
VjLintDiagnostic* vj_linter_check_file(VjLinter* linter, const char* file_path) {
    return vj::semantic::vj_linter_check_file_impl(linter, file_path);
}
VjLintDiagnostic* vj_linter_check_files(VjLinter* linter, const char** file_paths,
                                        size_t file_count) {
    return vj::semantic::vj_linter_check_files_impl(linter, file_paths, file_count);
}
VjLintSummary vj_linter_get_summary(const VjLinter* linter) {
    return vj::semantic::vj_linter_get_summary_impl(linter);
}
void vj_linter_clear(VjLinter* linter) { vj::semantic::vj_linter_clear_impl(linter); }
char* vj_linter_apply_fixes(VjLinter* linter, const char* source, size_t source_size,
                            VjLintDiagnostic* diagnostics, size_t* out_size) {
    return vj::semantic::vj_linter_apply_fixes_impl(linter, source, source_size, diagnostics,
                                                    out_size);
}
bool vj_linter_fix_file(VjLinter* linter, const char* file_path, VjLintDiagnostic* diagnostics) {
    return vj::semantic::vj_linter_fix_file_impl(linter, file_path, diagnostics);
}
void vj_lint_report(VjLintContext* ctx, VjLintRuleId rule_id, VjLintSeverity severity,
                    Location location, const char* message, ...) {
    va_list args;
    va_start(args, message);
    vj::semantic::vj_lint_report_impl_v(ctx, rule_id, severity, location, message, args);
    va_end(args);
}
void vj_lint_report_with_fix(VjLintContext* ctx, VjLintRuleId rule_id, VjLintSeverity severity,
                             Location location, const char* message, const VjLintFix* fix) {
    vj::semantic::vj_lint_report_with_fix_impl(ctx, rule_id, severity, location, message, fix);
}
VjLintTextEdit vj_lint_make_edit(VjLintContext* ctx, size_t start, size_t end,
                                 const char* text) {
    return vj::semantic::vj_lint_make_edit_impl(ctx, start, end, text);
}
VjLintFix* vj_lint_make_fix(VjLintContext* ctx, const char* description, VjLintTextEdit* edits,
                            size_t edit_count) {
    return vj::semantic::vj_lint_make_fix_impl(ctx, description, edits, edit_count);
}
size_t vj_linter_format_diagnostics(VjLintDiagnostic* diagnostics, VjLintOutputFormat format,
                                    char* buffer, size_t buffer_size) {
    return vj::semantic::vj_linter_format_diagnostics_impl(diagnostics, format, buffer,
                                                            buffer_size);
}
void vj_linter_print_diagnostics(VjLintDiagnostic* diagnostics, VjLintOutputFormat format,
                                 bool use_color) {
    vj::semantic::vj_linter_print_diagnostics_impl(diagnostics, format, use_color);
}
const char* vj_lint_rule_name(VjLintRuleId rule_id) {
    return vj::semantic::vj_lint_rule_name_impl(rule_id);
}
const char* vj_lint_severity_name(VjLintSeverity severity) {
    return vj::semantic::vj_lint_severity_name_impl(severity);
}
const char* vj_lint_category_name(VjLintCategory category) {
    return vj::semantic::vj_lint_category_name_impl(category);
}
bool vj_lint_check_naming(const char* name, VjLintRuleId convention) {
    return vj::semantic::vj_lint_check_naming_impl(name, convention);
}
void vj_linter_free_diagnostics(VjLintDiagnostic* diagnostics) {
    vj::semantic::vj_linter_free_diagnostics_impl(diagnostics);
}

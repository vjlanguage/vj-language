#include "vj/semantic_analyzer.hpp"
#include "vj/semantic_analyzer_impl.hpp"

SemanticConfig semantic_config_default(void) {
    return vj::semantic::semantic_config_default_impl();
}
SemanticAnalyzer* semantic_analyzer_create(const SemanticConfig* config, TypeContext* type_ctx,
                                           Arena* arena, VJModuleLoader* session_loader) {
    return vj::semantic::semantic_analyzer_create_impl(config, type_ctx, arena, session_loader);
}
void semantic_analyzer_destroy(SemanticAnalyzer* analyzer) {
    vj::semantic::semantic_analyzer_destroy_impl(analyzer);
}
void semantic_analyzer_reset(SemanticAnalyzer* analyzer) {
    vj::semantic::semantic_analyzer_reset_impl(analyzer);
}
bool semantic_register_builtins(SemanticAnalyzer* analyzer) {
    return vj::semantic::semantic_register_builtins_impl(analyzer);
}
bool semantic_prepare_source_context(SemanticAnalyzer* analyzer) {
    return vj::semantic::semantic_prepare_source_context_impl(analyzer);
}
bool semantic_analyze(SemanticAnalyzer* analyzer, ASTProgram* program) {
    return vj::semantic::semantic_analyze_impl(analyzer, program);
}
bool semantic_materialize_function_body(SemanticAnalyzer* analyzer,
                                        ASTProgram* program,
                                        ASTDecl* function_decl) {
    return vj::semantic::semantic_materialize_function_body_impl(
        analyzer, program, function_decl);
}
bool semantic_materialize_function_bodies(SemanticAnalyzer* analyzer,
                                          ASTProgram* program,
                                          ASTDecl* const* function_decls,
                                          size_t function_decl_count) {
    return vj::semantic::semantic_materialize_function_bodies_impl(
        analyzer, program, function_decls, function_decl_count);
}
bool semantic_run_pass(SemanticAnalyzer* analyzer, ASTProgram* program, SemanticPassType pass) {
    return vj::semantic::semantic_run_pass_impl(analyzer, program, pass);
}
bool semantic_pass_decl_collection(SemanticAnalyzer* analyzer, ASTProgram* program) {
    return vj::semantic::semantic_pass_decl_collection_impl(analyzer, program);
}
bool semantic_collect_import_declarations(SemanticAnalyzer* analyzer, ASTProgram* program) {
    return vj::semantic::semantic_collect_import_declarations_impl(analyzer, program);
}
bool semantic_prepare_deferred_source_program(SemanticAnalyzer* analyzer, ASTProgram* program) {
    return vj::semantic::semantic_prepare_deferred_source_program_impl(analyzer, program);
}
bool semantic_pass_type_resolution(SemanticAnalyzer* analyzer, ASTProgram* program) {
    return vj::semantic::semantic_pass_type_resolution_impl(analyzer, program);
}
bool semantic_pass_validation(SemanticAnalyzer* analyzer, ASTProgram* program) {
    return vj::semantic::semantic_pass_validation_impl(analyzer, program);
}
void semantic_add_error(SemanticAnalyzer* analyzer, SemanticErrorCode code, SemanticSeverity severity,
                        const char* message, uint32_t line, uint32_t column) {
    vj::semantic::semantic_add_error_impl(analyzer, code, severity, message, line, column);
}
void semantic_add_error_symbol(SemanticAnalyzer* analyzer, SemanticErrorCode code,
                               SemanticSeverity severity, const char* symbol_name,
                               const char* message, uint32_t line, uint32_t column) {
    vj::semantic::semantic_add_error_symbol_impl(analyzer, code, severity, symbol_name, message,
                                                 line, column);
}
void semantic_add_error_at(SemanticAnalyzer* analyzer, SemanticErrorCode code,
                           SemanticSeverity severity, const char* file_path,
                           const char* symbol_name, const char* message, uint32_t line,
                           uint32_t column) {
    vj::semantic::semantic_add_error_at_impl(analyzer, code, severity, file_path, symbol_name,
                                             message, line, column);
}
bool semantic_has_errors(const SemanticAnalyzer* analyzer) {
    return vj::semantic::semantic_has_errors_impl(analyzer);
}
size_t semantic_analyzer_error_count(const SemanticAnalyzer* analyzer) {
    return vj::semantic::semantic_analyzer_error_count_impl(analyzer);
}
size_t semantic_warning_count(const SemanticAnalyzer* analyzer) {
    return vj::semantic::semantic_warning_count_impl(analyzer);
}
const SemanticError* semantic_first_error(const SemanticAnalyzer* analyzer) {
    return vj::semantic::semantic_first_error_impl(analyzer);
}
void semantic_print_errors(const SemanticAnalyzer* analyzer) {
    vj::semantic::semantic_print_errors_impl(analyzer);
}
const PassResult* semantic_get_pass_result(const SemanticAnalyzer* analyzer, SemanticPassType pass) {
    return vj::semantic::semantic_get_pass_result_impl(analyzer, pass);
}
const char* semantic_pass_status_name(PassStatus status) {
    return vj::semantic::semantic_pass_status_name_impl(status);
}
const char* semantic_pass_type_name(SemanticPassType pass) {
    return vj::semantic::semantic_pass_type_name_impl(pass);
}
const AnalysisStats* semantic_get_stats(const SemanticAnalyzer* analyzer) {
    return vj::semantic::semantic_get_stats_impl(analyzer);
}
void semantic_print_stats(const SemanticAnalyzer* analyzer) {
    vj::semantic::semantic_print_stats_impl(analyzer);
}
void semantic_print_pass_info(const SemanticAnalyzer* analyzer) {
    vj::semantic::semantic_print_pass_info_impl(analyzer);
}
void semantic_print_profiling_report(const SemanticAnalyzer* analyzer) {
    vj::semantic::semantic_print_profiling_report_impl(analyzer);
}
size_t semantic_get_profiling_report(const SemanticAnalyzer* analyzer, char* buffer,
                                     size_t buffer_size) {
    return vj::semantic::semantic_get_profiling_report_impl(analyzer, buffer, buffer_size);
}
double semantic_get_pass_time_ms(const SemanticAnalyzer* analyzer, SemanticPassType pass) {
    return vj::semantic::semantic_get_pass_time_ms_impl(analyzer, pass);
}
double semantic_get_total_time_ms(const SemanticAnalyzer* analyzer) {
    return vj::semantic::semantic_get_total_time_ms_impl(analyzer);
}
bool semantic_is_pass_enabled(const SemanticAnalyzer* analyzer, SemanticPassType pass) {
    return vj::semantic::semantic_is_pass_enabled_impl(analyzer, pass);
}
bool semantic_should_stop(const SemanticAnalyzer* analyzer) {
    return vj::semantic::semantic_should_stop_impl(analyzer);
}
Scope* semantic_enter_scope(SemanticAnalyzer* analyzer, ScopeType type, const char* name) {
    return vj::semantic::semantic_enter_scope_impl(analyzer, type, name);
}
void semantic_exit_scope(SemanticAnalyzer* analyzer) {
    vj::semantic::semantic_exit_scope_impl(analyzer);
}
Scope* semantic_current_scope(const SemanticAnalyzer* analyzer) {
    return vj::semantic::semantic_current_scope_impl(analyzer);
}
Type* semantic_resolve_type(SemanticAnalyzer* analyzer, const char* type_name, size_t name_length) {
    return vj::semantic::semantic_resolve_type_impl(analyzer, type_name, name_length);
}
Type* semantic_analyze_lambda(SemanticAnalyzer* analyzer, ASTExpr* expr, Type* expected_type) {
    return vj::semantic::semantic_analyze_lambda_impl(analyzer, expr, expected_type);
}
void semantic_infer_lambda_param_types(SemanticAnalyzer* analyzer, ASTLambdaExpr* lambda,
                                       Type* expected_type) {
    vj::semantic::semantic_infer_lambda_param_types_impl(analyzer, lambda, expected_type);
}
Type* semantic_infer_lambda_return_type(SemanticAnalyzer* analyzer, ASTLambdaExpr* lambda,
                                        Scope* lambda_scope) {
    return vj::semantic::semantic_infer_lambda_return_type_impl(analyzer, lambda, lambda_scope);
}

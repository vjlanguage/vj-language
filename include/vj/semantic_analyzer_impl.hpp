#pragma once

#include "vj/semantic_analyzer.hpp"

namespace vj::semantic {

SemanticConfig semantic_config_default_impl(void);
SemanticAnalyzer* semantic_analyzer_create_impl(const SemanticConfig* config, TypeContext* type_ctx,
                                                Arena* arena, VJModuleLoader* session_loader);
void semantic_analyzer_destroy_impl(SemanticAnalyzer* analyzer);
void semantic_analyzer_reset_impl(SemanticAnalyzer* analyzer);
bool semantic_register_builtins_impl(SemanticAnalyzer* analyzer);
bool semantic_prepare_source_context_impl(SemanticAnalyzer* analyzer);
bool semantic_analyze_impl(SemanticAnalyzer* analyzer, ASTProgram* program);
bool semantic_materialize_function_body_impl(SemanticAnalyzer* analyzer,
                                              ASTProgram* program,
                                              ASTDecl* function_decl);
bool semantic_materialize_function_bodies_impl(SemanticAnalyzer* analyzer,
                                                ASTProgram* program,
                                                ASTDecl* const* function_decls,
                                                size_t function_decl_count);
bool semantic_run_pass_impl(SemanticAnalyzer* analyzer, ASTProgram* program, SemanticPassType pass);
bool semantic_pass_decl_collection_impl(SemanticAnalyzer* analyzer, ASTProgram* program);
bool semantic_collect_import_declarations_impl(SemanticAnalyzer* analyzer, ASTProgram* program);
bool semantic_prepare_deferred_source_program_impl(SemanticAnalyzer* analyzer,
                                                   ASTProgram* program);
bool semantic_pass_type_resolution_impl(SemanticAnalyzer* analyzer, ASTProgram* program);
bool semantic_pass_validation_impl(SemanticAnalyzer* analyzer, ASTProgram* program);
void semantic_add_error_impl(SemanticAnalyzer* analyzer, SemanticErrorCode code,
                             SemanticSeverity severity, const char* message, uint32_t line,
                             uint32_t column);
void semantic_add_error_symbol_impl(SemanticAnalyzer* analyzer, SemanticErrorCode code,
                                    SemanticSeverity severity, const char* symbol_name,
                                    const char* message, uint32_t line, uint32_t column);
void semantic_add_error_at_impl(SemanticAnalyzer* analyzer, SemanticErrorCode code,
                                SemanticSeverity severity, const char* file_path,
                                const char* symbol_name, const char* message, uint32_t line,
                                uint32_t column);
bool semantic_has_errors_impl(const SemanticAnalyzer* analyzer);
size_t semantic_analyzer_error_count_impl(const SemanticAnalyzer* analyzer);
size_t semantic_warning_count_impl(const SemanticAnalyzer* analyzer);
const SemanticError* semantic_first_error_impl(const SemanticAnalyzer* analyzer);
void semantic_print_errors_impl(const SemanticAnalyzer* analyzer);
const PassResult* semantic_get_pass_result_impl(const SemanticAnalyzer* analyzer,
                                                SemanticPassType pass);
const char* semantic_pass_status_name_impl(PassStatus status);
const char* semantic_pass_type_name_impl(SemanticPassType pass);
const AnalysisStats* semantic_get_stats_impl(const SemanticAnalyzer* analyzer);
void semantic_print_stats_impl(const SemanticAnalyzer* analyzer);
void semantic_print_pass_info_impl(const SemanticAnalyzer* analyzer);
void semantic_print_profiling_report_impl(const SemanticAnalyzer* analyzer);
size_t semantic_get_profiling_report_impl(const SemanticAnalyzer* analyzer, char* buffer,
                                          size_t buffer_size);
double semantic_get_pass_time_ms_impl(const SemanticAnalyzer* analyzer, SemanticPassType pass);
double semantic_get_total_time_ms_impl(const SemanticAnalyzer* analyzer);
bool semantic_is_pass_enabled_impl(const SemanticAnalyzer* analyzer, SemanticPassType pass);
bool semantic_should_stop_impl(const SemanticAnalyzer* analyzer);
Scope* semantic_enter_scope_impl(SemanticAnalyzer* analyzer, ScopeType type, const char* name);
void semantic_exit_scope_impl(SemanticAnalyzer* analyzer);
Scope* semantic_current_scope_impl(const SemanticAnalyzer* analyzer);
Type* semantic_resolve_type_impl(SemanticAnalyzer* analyzer, const char* type_name,
                                 size_t name_length);
Type* semantic_analyze_lambda_impl(SemanticAnalyzer* analyzer, ASTExpr* expr, Type* expected_type);
void semantic_infer_lambda_param_types_impl(SemanticAnalyzer* analyzer, ASTLambdaExpr* lambda,
                                            Type* expected_type);
Type* semantic_infer_lambda_return_type_impl(SemanticAnalyzer* analyzer, ASTLambdaExpr* lambda,
                                             Scope* lambda_scope);

}  // namespace vj::semantic

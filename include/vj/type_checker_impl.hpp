#pragma once

#include <cstdarg>

#include "vj/type_checker.hpp"
#include "vj/module.hpp"

namespace vj::semantic {

bool type_checker_init_impl(TypeChecker* checker, TypeContext* types, SymbolTable* symbols,
                            Arena* arena);
void type_checker_set_module_loader_impl(TypeChecker* checker, VJModuleLoader* module_loader);
void type_checker_set_package_session_impl(
    TypeChecker* checker, vj::PackageCompilationSession* package_session);
void type_checker_set_checked_call_facts_impl(
    TypeChecker* checker, std::vector<CheckedCallFact>* facts,
    std::unordered_set<CheckedCallFactKey, CheckedCallFactKeyHash>* keys);
void type_checker_set_checked_body_facts_impl(
    TypeChecker* checker, std::vector<CheckedBodyFact>* facts,
    std::unordered_set<CheckedBodyFactKey, CheckedBodyFactKeyHash>* keys,
    std::unordered_map<const ASTFuncDecl*, std::vector<size_t>>* indices,
    std::unordered_map<const ASTFuncDecl*, CheckedBodySummary>* summaries,
    std::unordered_map<const ASTDecl*, CheckedBodySummary>* global_summaries);
void type_checker_set_source_path_impl(TypeChecker* checker, const char* source_path);
void type_checker_destroy_impl(TypeChecker* checker);
void type_checker_reset_impl(TypeChecker* checker);
bool type_check_program_impl(TypeChecker* checker, const ASTProgram* program);
bool type_check_decl_impl(TypeChecker* checker, const ASTDecl* decl);
bool type_check_var_decl_impl(TypeChecker* checker, const ASTVarDecl* decl, Location loc);
bool type_check_func_decl_impl(TypeChecker* checker, const ASTFuncDecl* decl, Location loc);
bool type_check_destruct_decl_impl(TypeChecker* checker, const ASTDestructDecl* decl, Location loc);
bool type_check_stmt_impl(TypeChecker* checker, const ASTStmt* stmt);
bool type_check_expr_stmt_impl(TypeChecker* checker, const ASTStmt* stmt);
bool type_check_block_stmt_impl(TypeChecker* checker, const ASTStmt* stmt);
bool type_check_if_stmt_impl(TypeChecker* checker, const ASTStmt* stmt);
bool type_check_while_stmt_impl(TypeChecker* checker, const ASTStmt* stmt);
bool type_check_for_stmt_impl(TypeChecker* checker, const ASTStmt* stmt);
bool type_check_for_in_stmt_impl(TypeChecker* checker, const ASTStmt* stmt);
bool type_check_return_stmt_impl(TypeChecker* checker, const ASTStmt* stmt);
bool type_check_break_stmt_impl(TypeChecker* checker, const ASTStmt* stmt);
bool type_check_continue_stmt_impl(TypeChecker* checker, const ASTStmt* stmt);
Type* type_check_expr_impl(TypeChecker* checker, const ASTExpr* expr);
Type* type_check_literal_impl(TypeChecker* checker, const ASTExpr* expr);
Type* type_check_integer_impl(TypeChecker* checker, const ASTExpr* expr);
Type* type_check_float_impl(TypeChecker* checker, const ASTExpr* expr);
Type* type_check_string_impl(TypeChecker* checker, const ASTExpr* expr);
Type* type_check_bool_impl(TypeChecker* checker, const ASTExpr* expr);
Type* type_check_null_impl(TypeChecker* checker, const ASTExpr* expr);
Type* type_check_array_literal_impl(TypeChecker* checker, const ASTExpr* expr);
Type* type_check_identifier_impl(TypeChecker* checker, const ASTExpr* expr);
Type* type_check_call_impl(TypeChecker* checker, const ASTExpr* expr);
Type* type_check_member_impl(TypeChecker* checker, const ASTExpr* expr);
Type* type_check_index_impl(TypeChecker* checker, const ASTExpr* expr);
Type* type_check_assignment_impl(TypeChecker* checker, const ASTExpr* expr);
Type* type_check_lambda_impl(TypeChecker* checker, const ASTExpr* expr);
Type* type_check_struct_literal_impl(TypeChecker* checker, const ASTExpr* expr);
Type* type_check_binary_impl(TypeChecker* checker, const ASTExpr* expr);
Type* type_check_unary_impl(TypeChecker* checker, const ASTExpr* expr);
Type* type_check_ternary_impl(TypeChecker* checker, const ASTExpr* expr);
void type_checker_add_error_impl(TypeChecker* checker, TypeErrorSeverity severity,
                                 TypeErrorCode code, const char* message, Location location,
                                 const Type* expected, const Type* actual);
void type_checker_add_error_fmt_v_impl(TypeChecker* checker, TypeErrorSeverity severity,
                                       TypeErrorCode code, Location location,
                                       const Type* expected, const Type* actual, const char* fmt,
                                       va_list args);
void type_checker_add_error_fmt_impl(TypeChecker* checker, TypeErrorSeverity severity,
                                     TypeErrorCode code, Location location,
                                     const Type* expected, const Type* actual, const char* fmt, ...);
bool type_checker_has_errors_impl(const TypeChecker* checker);
bool type_checker_has_warnings_impl(const TypeChecker* checker);
size_t type_checker_error_count_impl(const TypeChecker* checker);
const TypeError* type_checker_get_error_impl(const TypeChecker* checker, size_t index);
void type_checker_print_errors_impl(const TypeChecker* checker);
bool type_is_arithmetic_impl(const Type* type);
bool type_is_comparable_impl(const Type* type);
bool type_is_equatable_impl(const Type* type);
bool type_is_logical_impl(const Type* type);
Type* type_binary_result_impl(TypeChecker* checker, ASTTokenKind op, const Type* left,
                              const Type* right);
Type* type_unary_result_impl(TypeChecker* checker, ASTTokenKind op, const Type* operand);
void type_checker_enter_function_impl(TypeChecker* checker, Type* return_type, const char* name);
void type_checker_exit_function_impl(TypeChecker* checker);
void type_checker_enter_loop_impl(TypeChecker* checker);
void type_checker_exit_loop_impl(TypeChecker* checker);
bool type_checker_in_function_impl(const TypeChecker* checker);
bool type_checker_in_loop_impl(const TypeChecker* checker);
Type* type_checker_current_return_type_impl(const TypeChecker* checker);
Type* type_checker_resolve_type_impl(TypeChecker* checker, const char* type_name, size_t name_length);
Type* type_checker_resolve_type_expr_impl(TypeChecker* checker, const ASTTypeExpr* type_expr);
const char* type_error_code_name_impl(TypeErrorCode code);
bool type_checker_types_compatible_cached_impl(TypeChecker* checker, const Type* type1,
                                               const Type* type2);
const TypeCheckerStats* type_checker_get_stats_impl(const TypeChecker* checker);
void type_checker_print_stats_impl(const TypeChecker* checker);
void type_checker_clear_caches_impl(TypeChecker* checker);
GenericContext* type_checker_enter_generic_impl(TypeChecker* checker, const char** param_names,
                                                const size_t* param_name_lengths,
                                                Type** param_constraints, size_t param_count);
void type_checker_exit_generic_impl(TypeChecker* checker);
Type* type_checker_lookup_type_param_impl(TypeChecker* checker, const char* name, size_t name_length);
bool type_checker_in_generic_context_impl(const TypeChecker* checker);
size_t type_checker_infer_type_args_impl(TypeChecker* checker, Type* generic_func, Type** arg_types,
                                         size_t arg_count, Type** out_type_args,
                                         size_t type_arg_capacity);
void type_checker_generic_error_impl(TypeChecker* checker, TypeErrorCode code, Location location,
                                     const char* message, ...);
void type_checker_generic_error_v_impl(TypeChecker* checker, TypeErrorCode code, Location location,
                                       const char* message, va_list args);

}  // namespace vj::semantic

#include <cstdarg>

#include "vj/type_checker.hpp"
#include "vj/type_checker_view.hpp"
#include "vj/type_checker_impl.hpp"

bool type_checker_init(TypeChecker* checker, TypeContext* types, SymbolTable* symbols, Arena* arena) {
    return vj::semantic::type_checker_init_impl(checker, types, symbols, arena);
}
void type_checker_set_module_loader(TypeChecker* checker, VJModuleLoader* module_loader) {
    vj::semantic::type_checker_set_module_loader_impl(checker, module_loader);
}
void type_checker_set_package_session(TypeChecker* checker,
                                      vj::PackageCompilationSession* package_session) {
    vj::semantic::type_checker_set_package_session_impl(checker, package_session);
}
void type_checker_set_checked_call_facts(TypeChecker* checker,
                                         std::vector<CheckedCallFact>* facts,
                                         std::unordered_set<CheckedCallFactKey, CheckedCallFactKeyHash>* keys) {
    vj::semantic::type_checker_set_checked_call_facts_impl(checker, facts, keys);
}
void type_checker_set_checked_body_facts(TypeChecker* checker,
                                         std::vector<CheckedBodyFact>* facts,
                                         std::unordered_set<CheckedBodyFactKey, CheckedBodyFactKeyHash>* keys,
                                         std::unordered_map<const ASTFuncDecl*, std::vector<size_t>>* indices,
                                         std::unordered_map<const ASTFuncDecl*, CheckedBodySummary>* summaries,
                                         std::unordered_map<const ASTDecl*, CheckedBodySummary>* global_summaries) {
    vj::semantic::type_checker_set_checked_body_facts_impl(
        checker, facts, keys, indices, summaries, global_summaries);
}
void type_checker_set_source_path(TypeChecker* checker, const char* source_path) {
    vj::semantic::type_checker_set_source_path_impl(checker, source_path);
}
void type_checker_destroy(TypeChecker* checker) {
    vj::semantic::type_checker_destroy_impl(checker);
}
void type_checker_reset(TypeChecker* checker) { vj::semantic::type_checker_reset_impl(checker); }
bool type_check_program(TypeChecker* checker, const ASTProgram* program) {
    return vj::semantic::type_check_program_impl(checker, program);
}
bool type_check_decl(TypeChecker* checker, const ASTDecl* decl) {
    return vj::semantic::type_check_decl_impl(checker, decl);
}
bool type_check_var_decl(TypeChecker* checker, const ASTVarDecl* decl, Location loc) {
    return vj::semantic::type_check_var_decl_impl(checker, decl, loc);
}
bool type_check_var_decl(TypeChecker* checker, const ASTVarDecl* decl,
                         vj::parser::ParserTokenLocation location) {
    return vj::semantic::type_check_var_decl_impl(checker, decl, location.to_legacy());
}
bool type_check_func_decl(TypeChecker* checker, const ASTFuncDecl* decl, Location loc) {
    return vj::semantic::type_check_func_decl_impl(checker, decl, loc);
}
bool type_check_func_decl(TypeChecker* checker, const ASTFuncDecl* decl,
                          vj::parser::ParserTokenLocation location) {
    return vj::semantic::type_check_func_decl_impl(checker, decl, location.to_legacy());
}
bool type_check_destruct_decl(TypeChecker* checker, const ASTDestructDecl* decl, Location loc) {
    return vj::semantic::type_check_destruct_decl_impl(checker, decl, loc);
}
bool type_check_destruct_decl(TypeChecker* checker, const ASTDestructDecl* decl,
                              vj::parser::ParserTokenLocation location) {
    return vj::semantic::type_check_destruct_decl_impl(checker, decl, location.to_legacy());
}
bool type_check_stmt(TypeChecker* checker, const ASTStmt* stmt) {
    return vj::semantic::type_check_stmt_impl(checker, stmt);
}
bool type_check_expr_stmt(TypeChecker* checker, const ASTStmt* stmt) {
    return vj::semantic::type_check_expr_stmt_impl(checker, stmt);
}
bool type_check_block_stmt(TypeChecker* checker, const ASTStmt* stmt) {
    return vj::semantic::type_check_block_stmt_impl(checker, stmt);
}
bool type_check_if_stmt(TypeChecker* checker, const ASTStmt* stmt) {
    return vj::semantic::type_check_if_stmt_impl(checker, stmt);
}
bool type_check_while_stmt(TypeChecker* checker, const ASTStmt* stmt) {
    return vj::semantic::type_check_while_stmt_impl(checker, stmt);
}
bool type_check_for_stmt(TypeChecker* checker, const ASTStmt* stmt) {
    return vj::semantic::type_check_for_stmt_impl(checker, stmt);
}
bool type_check_for_in_stmt(TypeChecker* checker, const ASTStmt* stmt) {
    return vj::semantic::type_check_for_in_stmt_impl(checker, stmt);
}
bool type_check_return_stmt(TypeChecker* checker, const ASTStmt* stmt) {
    return vj::semantic::type_check_return_stmt_impl(checker, stmt);
}
bool type_check_break_stmt(TypeChecker* checker, const ASTStmt* stmt) {
    return vj::semantic::type_check_break_stmt_impl(checker, stmt);
}
bool type_check_continue_stmt(TypeChecker* checker, const ASTStmt* stmt) {
    return vj::semantic::type_check_continue_stmt_impl(checker, stmt);
}
Type* type_check_expr(TypeChecker* checker, const ASTExpr* expr) {
    return vj::semantic::type_check_expr_impl(checker, expr);
}
Type* type_check_literal(TypeChecker* checker, const ASTExpr* expr) {
    return vj::semantic::type_check_literal_impl(checker, expr);
}
Type* type_check_integer(TypeChecker* checker, const ASTExpr* expr) {
    return vj::semantic::type_check_integer_impl(checker, expr);
}
Type* type_check_float(TypeChecker* checker, const ASTExpr* expr) {
    return vj::semantic::type_check_float_impl(checker, expr);
}
Type* type_check_string(TypeChecker* checker, const ASTExpr* expr) {
    return vj::semantic::type_check_string_impl(checker, expr);
}
Type* type_check_bool(TypeChecker* checker, const ASTExpr* expr) {
    return vj::semantic::type_check_bool_impl(checker, expr);
}
Type* type_check_null(TypeChecker* checker, const ASTExpr* expr) {
    return vj::semantic::type_check_null_impl(checker, expr);
}
Type* type_check_array_literal(TypeChecker* checker, const ASTExpr* expr) {
    return vj::semantic::type_check_array_literal_impl(checker, expr);
}
Type* type_check_identifier(TypeChecker* checker, const ASTExpr* expr) {
    return vj::semantic::type_check_identifier_impl(checker, expr);
}
Type* type_check_call(TypeChecker* checker, const ASTExpr* expr) {
    return vj::semantic::type_check_call_impl(checker, expr);
}
Type* type_check_member(TypeChecker* checker, const ASTExpr* expr) {
    return vj::semantic::type_check_member_impl(checker, expr);
}
Type* type_check_index(TypeChecker* checker, const ASTExpr* expr) {
    return vj::semantic::type_check_index_impl(checker, expr);
}
Type* type_check_assignment(TypeChecker* checker, const ASTExpr* expr) {
    return vj::semantic::type_check_assignment_impl(checker, expr);
}
Type* type_check_lambda(TypeChecker* checker, const ASTExpr* expr) {
    return vj::semantic::type_check_lambda_impl(checker, expr);
}
Type* type_check_struct_literal(TypeChecker* checker, const ASTExpr* expr) {
    return vj::semantic::type_check_struct_literal_impl(checker, expr);
}
Type* type_check_binary(TypeChecker* checker, const ASTExpr* expr) {
    return vj::semantic::type_check_binary_impl(checker, expr);
}
Type* type_check_unary(TypeChecker* checker, const ASTExpr* expr) {
    return vj::semantic::type_check_unary_impl(checker, expr);
}
Type* type_check_ternary(TypeChecker* checker, const ASTExpr* expr) {
    return vj::semantic::type_check_ternary_impl(checker, expr);
}
void type_checker_add_error(TypeChecker* checker, TypeErrorSeverity severity, TypeErrorCode code,
                            const char* message, Location location, const Type* expected,
                            const Type* actual) {
    vj::semantic::type_checker_add_error_impl(checker, severity, code, message, location, expected,
                                              actual);
}
void type_checker_add_error(TypeChecker* checker, TypeErrorSeverity severity, TypeErrorCode code,
                            const char* message, vj::parser::ParserTokenLocation location,
                            const Type* expected, const Type* actual) {
    vj::semantic::type_checker_add_error_impl(checker, severity, code, message,
                                              location.to_legacy(), expected, actual);
}
void type_checker_add_error_fmt(TypeChecker* checker, TypeErrorSeverity severity,
                                TypeErrorCode code, Location location, const Type* expected,
                                const Type* actual, const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    vj::semantic::type_checker_add_error_fmt_v_impl(checker, severity, code, location, expected,
                                                    actual, fmt, args);
    va_end(args);
}
void type_checker_add_error_fmt(TypeChecker* checker, TypeErrorSeverity severity,
                                TypeErrorCode code,
                                vj::parser::ParserTokenLocation location,
                                const Type* expected, const Type* actual, const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    vj::semantic::type_checker_add_error_fmt_v_impl(
        checker, severity, code, location.to_legacy(), expected, actual, fmt, args);
    va_end(args);
}
bool type_checker_has_errors(const TypeChecker* checker) {
    return vj::semantic::type_checker_has_errors_impl(checker);
}
bool type_checker_has_warnings(const TypeChecker* checker) {
    return vj::semantic::type_checker_has_warnings_impl(checker);
}
size_t type_checker_error_count(const TypeChecker* checker) {
    return vj::semantic::type_checker_error_count_impl(checker);
}
const TypeError* type_checker_get_error(const TypeChecker* checker, size_t index) {
    return vj::semantic::type_checker_get_error_impl(checker, index);
}
void type_checker_print_errors(const TypeChecker* checker) {
    vj::semantic::type_checker_print_errors_impl(checker);
}
bool type_is_arithmetic(const Type* type) { return vj::semantic::type_is_arithmetic_impl(type); }
bool type_is_comparable(const Type* type) { return vj::semantic::type_is_comparable_impl(type); }
bool type_is_equatable(const Type* type) { return vj::semantic::type_is_equatable_impl(type); }
bool type_is_logical(const Type* type) { return vj::semantic::type_is_logical_impl(type); }
Type* type_binary_result(TypeChecker* checker, VJTokenType op, const Type* left, const Type* right) {
    return vj::semantic::type_binary_result_impl(checker, ast_token_kind(op), left, right);
}
Type* type_binary_result(TypeChecker* checker, ASTTokenKind op, const Type* left,
                         const Type* right) {
    return vj::semantic::type_binary_result_impl(checker, op, left, right);
}
Type* type_unary_result(TypeChecker* checker, VJTokenType op, const Type* operand) {
    return vj::semantic::type_unary_result_impl(checker, ast_token_kind(op), operand);
}
Type* type_unary_result(TypeChecker* checker, ASTTokenKind op, const Type* operand) {
    return vj::semantic::type_unary_result_impl(checker, op, operand);
}
void type_checker_enter_function(TypeChecker* checker, Type* return_type, const char* name) {
    vj::semantic::type_checker_enter_function_impl(checker, return_type, name);
}
void type_checker_exit_function(TypeChecker* checker) {
    vj::semantic::type_checker_exit_function_impl(checker);
}
void type_checker_enter_loop(TypeChecker* checker) {
    vj::semantic::type_checker_enter_loop_impl(checker);
}
void type_checker_exit_loop(TypeChecker* checker) {
    vj::semantic::type_checker_exit_loop_impl(checker);
}
bool type_checker_in_function(const TypeChecker* checker) {
    return vj::semantic::type_checker_in_function_impl(checker);
}
bool type_checker_in_loop(const TypeChecker* checker) {
    return vj::semantic::type_checker_in_loop_impl(checker);
}
Type* type_checker_current_return_type(const TypeChecker* checker) {
    return vj::semantic::type_checker_current_return_type_impl(checker);
}
Type* type_checker_resolve_type(TypeChecker* checker, const char* type_name, size_t name_length) {
    return vj::semantic::type_checker_resolve_type_impl(checker, type_name, name_length);
}
Type* type_checker_resolve_type_expr(TypeChecker* checker, const ASTTypeExpr* type_expr) {
    return vj::semantic::type_checker_resolve_type_expr_impl(checker, type_expr);
}
const char* type_error_code_name(TypeErrorCode code) {
    return vj::semantic::type_error_code_name_impl(code);
}
bool type_checker_types_compatible_cached(TypeChecker* checker, const Type* type1,
                                          const Type* type2) {
    return vj::semantic::type_checker_types_compatible_cached_impl(checker, type1, type2);
}
const TypeCheckerStats* type_checker_get_stats(const TypeChecker* checker) {
    return vj::semantic::type_checker_get_stats_impl(checker);
}
void type_checker_print_stats(const TypeChecker* checker) {
    vj::semantic::type_checker_print_stats_impl(checker);
}
void type_checker_clear_caches(TypeChecker* checker) {
    vj::semantic::type_checker_clear_caches_impl(checker);
}
GenericContext* type_checker_enter_generic(TypeChecker* checker, const char** param_names,
                                           const size_t* param_name_lengths,
                                           Type** param_constraints, size_t param_count) {
    return vj::semantic::type_checker_enter_generic_impl(checker, param_names, param_name_lengths,
                                                         param_constraints, param_count);
}
void type_checker_exit_generic(TypeChecker* checker) {
    vj::semantic::type_checker_exit_generic_impl(checker);
}
Type* type_checker_lookup_type_param(TypeChecker* checker, const char* name, size_t name_length) {
    return vj::semantic::type_checker_lookup_type_param_impl(checker, name, name_length);
}
bool type_checker_in_generic_context(const TypeChecker* checker) {
    return vj::semantic::type_checker_in_generic_context_impl(checker);
}
size_t type_checker_infer_type_args(TypeChecker* checker, Type* generic_func, Type** arg_types,
                                    size_t arg_count, Type** out_type_args,
                                    size_t type_arg_capacity) {
    return vj::semantic::type_checker_infer_type_args_impl(checker, generic_func, arg_types,
                                                           arg_count, out_type_args,
                                                           type_arg_capacity);
}
void type_checker_generic_error(TypeChecker* checker, TypeErrorCode code, Location location,
                                const char* message, ...) {
    va_list args;
    va_start(args, message);
    vj::semantic::type_checker_generic_error_v_impl(checker, code, location, message, args);
    va_end(args);
}
void type_checker_generic_error(TypeChecker* checker, TypeErrorCode code,
                                vj::parser::ParserTokenLocation location,
                                const char* message, ...) {
    va_list args;
    va_start(args, message);
    vj::semantic::type_checker_generic_error_v_impl(
        checker, code, location.to_legacy(), message, args);
    va_end(args);
}

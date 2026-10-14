#include "vj/resolver.hpp"
#include "vj/resolver_impl.hpp"

bool resolver_init(Resolver* resolver, SymbolTable* symbols, TypeContext* types, Arena* arena) {
    return vj::semantic::resolver_init_impl(resolver, symbols, types, arena);
}
void resolver_destroy(Resolver* resolver) { vj::semantic::resolver_destroy_impl(resolver); }
void resolver_reset(Resolver* resolver) { vj::semantic::resolver_reset_impl(resolver); }
ResolveResult resolver_resolve_variable(Resolver* resolver, const char* name) {
    return vj::semantic::resolver_resolve_variable_impl(resolver, name);
}
ResolveResult resolver_resolve_function(Resolver* resolver, const char* name) {
    return vj::semantic::resolver_resolve_function_impl(resolver, name);
}
ResolveResult resolver_resolve_type(Resolver* resolver, const char* name, size_t name_length) {
    return vj::semantic::resolver_resolve_type_impl(resolver, name, name_length);
}
ResolveResult resolver_resolve_identifier(Resolver* resolver, const char* name) {
    return vj::semantic::resolver_resolve_identifier_impl(resolver, name);
}
ResolveResult resolver_resolve_qualified(Resolver* resolver, const char** parts, size_t part_count) {
    return vj::semantic::resolver_resolve_qualified_impl(resolver, parts, part_count);
}
bool resolver_resolve_expr(Resolver* resolver, ASTExpr* expr) {
    return vj::semantic::resolver_resolve_expr_impl(resolver, expr);
}
bool resolver_resolve_stmt(Resolver* resolver, ASTStmt* stmt) {
    return vj::semantic::resolver_resolve_stmt_impl(resolver, stmt);
}
bool resolver_resolve_decl(Resolver* resolver, ASTDecl* decl) {
    return vj::semantic::resolver_resolve_decl_impl(resolver, decl);
}
bool resolver_resolve_program(Resolver* resolver, ASTProgram* program) {
    return vj::semantic::resolver_resolve_program_impl(resolver, program);
}
Symbol* resolver_register_variable(Resolver* resolver, const char* name, Type* type, bool is_mutable,
                                   uint32_t line, uint32_t column) {
    return vj::semantic::resolver_register_variable_impl(resolver, name, type, is_mutable, line,
                                                    column);
}
Symbol* resolver_register_function(Resolver* resolver, const char* name, Type* type,
                                   uint32_t line, uint32_t column) {
    return vj::semantic::resolver_register_function_impl(resolver, name, type, line, column);
}
Symbol* resolver_register_type(Resolver* resolver, const char* name, Type* type, uint32_t line,
                               uint32_t column) {
    return vj::semantic::resolver_register_type_impl(resolver, name, type, line, column);
}
Scope* resolver_enter_scope(Resolver* resolver, int type, const char* name) {
    return vj::semantic::resolver_enter_scope_impl(resolver, type, name);
}
void resolver_exit_scope(Resolver* resolver) { vj::semantic::resolver_exit_scope_impl(resolver); }
Scope* resolver_current_scope(const Resolver* resolver) {
    return vj::semantic::resolver_current_scope_impl(resolver);
}
bool resolver_check_visibility(const Resolver* resolver, const Symbol* symbol) {
    return vj::semantic::resolver_check_visibility_impl(resolver, symbol);
}
void resolver_set_current_module(Resolver* resolver, const char* module_path) {
    vj::semantic::resolver_set_current_module_impl(resolver, module_path);
}
void resolver_set_crate_name(Resolver* resolver, const char* crate_name) {
    vj::semantic::resolver_set_crate_name_impl(resolver, crate_name);
}
bool resolver_has_errors(const Resolver* resolver) {
    return vj::semantic::resolver_has_errors_impl(resolver);
}
bool resolver_has_warnings(const Resolver* resolver) {
    return vj::semantic::resolver_has_warnings_impl(resolver);
}
size_t resolver_error_count(const Resolver* resolver) {
    return vj::semantic::resolver_error_count_impl(resolver);
}
size_t resolver_warning_count(const Resolver* resolver) {
    return vj::semantic::resolver_warning_count_impl(resolver);
}
const ResolveError* resolver_first_error(const Resolver* resolver) {
    return vj::semantic::resolver_first_error_impl(resolver);
}
void resolver_print_errors(const Resolver* resolver) {
    vj::semantic::resolver_print_errors_impl(resolver);
}
void resolver_add_error(Resolver* resolver, ResolveErrorCode code, ResolveErrorSeverity severity,
                        const char* name, const char* message, uint32_t line, uint32_t column) {
    vj::semantic::resolver_add_error_impl(resolver, code, severity, name, message, line, column);
}
void resolver_print_stats(const Resolver* resolver) {
    vj::semantic::resolver_print_stats_impl(resolver);
}
void resolver_reset_stats(Resolver* resolver) { vj::semantic::resolver_reset_stats_impl(resolver); }
const char* resolve_error_name(ResolveErrorCode code) {
    return vj::semantic::resolve_error_name_impl(code);
}
const char* resolve_severity_name(ResolveErrorSeverity severity) {
    return vj::semantic::resolve_severity_name_impl(severity);
}

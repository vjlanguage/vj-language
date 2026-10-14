#pragma once

#include "vj/resolver.hpp"

namespace vj::semantic {

bool resolver_init_impl(Resolver* resolver, SymbolTable* symbols, TypeContext* types, Arena* arena);
void resolver_destroy_impl(Resolver* resolver);
void resolver_reset_impl(Resolver* resolver);
ResolveResult resolver_resolve_variable_impl(Resolver* resolver, const char* name);
ResolveResult resolver_resolve_function_impl(Resolver* resolver, const char* name);
ResolveResult resolver_resolve_type_impl(Resolver* resolver, const char* name, size_t name_length);
ResolveResult resolver_resolve_identifier_impl(Resolver* resolver, const char* name);
ResolveResult resolver_resolve_qualified_impl(Resolver* resolver, const char** parts, size_t part_count);
bool resolver_resolve_expr_impl(Resolver* resolver, ASTExpr* expr);
bool resolver_resolve_stmt_impl(Resolver* resolver, ASTStmt* stmt);
bool resolver_resolve_decl_impl(Resolver* resolver, ASTDecl* decl);
bool resolver_resolve_program_impl(Resolver* resolver, ASTProgram* program);
Symbol* resolver_register_variable_impl(Resolver* resolver, const char* name, Type* type,
                                   bool is_mutable, uint32_t line, uint32_t column);
Symbol* resolver_register_function_impl(Resolver* resolver, const char* name, Type* type,
                                   uint32_t line, uint32_t column);
Symbol* resolver_register_type_impl(Resolver* resolver, const char* name, Type* type,
                               uint32_t line, uint32_t column);
Scope* resolver_enter_scope_impl(Resolver* resolver, int type, const char* name);
void resolver_exit_scope_impl(Resolver* resolver);
Scope* resolver_current_scope_impl(const Resolver* resolver);
bool resolver_check_visibility_impl(const Resolver* resolver, const Symbol* symbol);
void resolver_set_current_module_impl(Resolver* resolver, const char* module_path);
void resolver_set_crate_name_impl(Resolver* resolver, const char* crate_name);
bool resolver_has_errors_impl(const Resolver* resolver);
bool resolver_has_warnings_impl(const Resolver* resolver);
size_t resolver_error_count_impl(const Resolver* resolver);
size_t resolver_warning_count_impl(const Resolver* resolver);
const ResolveError* resolver_first_error_impl(const Resolver* resolver);
void resolver_print_errors_impl(const Resolver* resolver);
void resolver_add_error_impl(Resolver* resolver, ResolveErrorCode code, ResolveErrorSeverity severity,
                        const char* name, const char* message, uint32_t line, uint32_t column);
void resolver_print_stats_impl(const Resolver* resolver);
void resolver_reset_stats_impl(Resolver* resolver);
const char* resolve_error_name_impl(ResolveErrorCode code);
const char* resolve_severity_name_impl(ResolveErrorSeverity severity);

}  // namespace vj::semantic

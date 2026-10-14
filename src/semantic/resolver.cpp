/**
 * @file resolver.c
 * @brief Name Resolution Implementation
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 */

#include "vj/arena.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#include "vj/token.hpp"
#include <cstdint>
#include "vj/resolver.hpp"
#include "vj/symbol_table.hpp"
#include "vj/type.hpp"
#include "vj/scope.hpp"
#include "vj/ast.hpp"
#include "vj/resolver_impl.hpp"

using enum Visibility;
using enum ASTPatternKind;
using enum ASTWorkflowControlKind;

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <string>

#define resolver_init resolver_init_impl
#define resolver_destroy resolver_destroy_impl
#define resolver_reset resolver_reset_impl
#define resolver_resolve_variable resolver_resolve_variable_impl
#define resolver_resolve_function resolver_resolve_function_impl
#define resolver_resolve_type resolver_resolve_type_impl
#define resolver_resolve_identifier resolver_resolve_identifier_impl
#define resolver_resolve_qualified resolver_resolve_qualified_impl
#define resolver_resolve_expr resolver_resolve_expr_impl
#define resolver_resolve_stmt resolver_resolve_stmt_impl
#define resolver_resolve_decl resolver_resolve_decl_impl
#define resolver_resolve_program resolver_resolve_program_impl
#define resolver_register_variable resolver_register_variable_impl
#define resolver_register_function resolver_register_function_impl
#define resolver_register_type resolver_register_type_impl
#define resolver_enter_scope resolver_enter_scope_impl
#define resolver_exit_scope resolver_exit_scope_impl
#define resolver_current_scope resolver_current_scope_impl
#define resolver_check_visibility resolver_check_visibility_impl
#define resolver_set_current_module resolver_set_current_module_impl
#define resolver_set_crate_name resolver_set_crate_name_impl
#define resolver_has_errors resolver_has_errors_impl
#define resolver_has_warnings resolver_has_warnings_impl
#define resolver_error_count resolver_error_count_impl
#define resolver_warning_count resolver_warning_count_impl
#define resolver_first_error resolver_first_error_impl
#define resolver_print_errors resolver_print_errors_impl
#define resolver_add_error resolver_add_error_impl
#define resolver_print_stats resolver_print_stats_impl
#define resolver_reset_stats resolver_reset_stats_impl
#define resolve_error_name resolve_error_name_impl
#define resolve_severity_name resolve_severity_name_impl

namespace vj::semantic {


// ============================================================================
// Internal Helpers
// ============================================================================

static ResolveError* alloc_error(Resolver* resolver) {
    ResolveError* err =
        static_cast<ResolveError*>(arena_alloc(resolver->arena, sizeof(ResolveError)));
    if (err) {
        memset(err, 0, sizeof(ResolveError));
    }
    return err;
}

static void add_error_to_list(Resolver* resolver, ResolveError* err) {
    if (!resolver->errors) {
        resolver->errors = err;
        resolver->errors_tail = err;
    } else {
        resolver->errors_tail->next = err;
        resolver->errors_tail = err;
    }

    if (err->severity == RESOLVE_SEVERITY_ERROR) {
        resolver->error_count++;
    } else if (err->severity == RESOLVE_SEVERITY_WARNING) {
        resolver->warning_count++;
    }
}

static ResolveResult make_success(Symbol* symbol) {
    return ResolveResult{.success = true,
                         .symbol = symbol,
                         .type = symbol ? symbol->type : nullptr,
                         .error_code = RESOLVE_OK,
                         .error_message = nullptr};
}

static ResolveResult make_error(ResolveErrorCode code, const char* message) {
    return ResolveResult{.success = false,
                         .symbol = nullptr,
                         .type = nullptr,
                         .error_code = code,
                         .error_message = message};
}

static ResolveResult make_type_result(Type* type) {
    return ResolveResult{.success = type != nullptr,
                         .symbol = nullptr,
                         .type = type,
                         .error_code = type ? RESOLVE_OK : RESOLVE_ERR_UNDEFINED_TYPE,
                         .error_message = type ? nullptr : "Type not found"};
}

static bool append_member_name(const ASTExpr* expression, std::string* name) {
    if (expression == nullptr || name == nullptr) return false;
    if (expression->type == EXPR_IDENTIFIER) {
        if (expression->as.identifier.name == nullptr ||
            expression->as.identifier.length == 0) return false;
        name->append(expression->as.identifier.name, expression->as.identifier.length);
        return true;
    }
    if (expression->type != EXPR_MEMBER || expression->as.member.object == nullptr ||
        expression->as.member.member == nullptr ||
        expression->as.member.member_length == 0 ||
        !append_member_name(expression->as.member.object, name)) return false;
    name->push_back('.');
    name->append(expression->as.member.member, expression->as.member.member_length);
    return true;
}

static bool resolve_qualified_activity_callee(Resolver* resolver, ASTExpr* callee) {
    if (resolver == nullptr || resolver->symbols == nullptr || callee == nullptr ||
        callee->type != EXPR_MEMBER) return false;
    std::string name;
    if (!append_member_name(callee, &name)) return false;
    Symbol* symbol = symbol_table_lookup(resolver->symbols, name.c_str());
    while (symbol != nullptr) {
        if (symbol->kind == SYMBOL_FUNCTION && symbol->declaration != nullptr) {
            auto* declaration = symbol->declaration;
            if (declaration->type == DECL_FUNCTION && declaration->as.func.is_activity) {
                callee->is_workflow_activity = true;
                return true;
            }
        }
        symbol = const_cast<Symbol*>(symbol_table_overload_next(symbol));
    }
    return false;
}

static Symbol* struct_def_add_to_symbol_table(Resolver* resolver, ASTStructDecl* struct_decl,
                                              const Location* location) {
    if (!resolver || !resolver->symbols || !struct_decl || !struct_decl->name ||
        struct_decl->name_length == 0) {
        return nullptr;
    }

    char* name = static_cast<char*>(arena_alloc(resolver->arena, struct_decl->name_length + 1));
    if (!name) {
        return nullptr;
    }

    memcpy(name, struct_decl->name, struct_decl->name_length);
    name[struct_decl->name_length] = '\0';

    Symbol* existing = symbol_table_lookup(resolver->symbols, name);
    if (existing) {
        if (existing->kind == SYMBOL_STRUCT || existing->kind == SYMBOL_TYPE) {
            return existing;
        }
        return nullptr;
    }

    SourceLocation loc = source_location_create(nullptr, 0, 0, 0);
    if (location) {
        loc = source_location_create(nullptr, static_cast<uint32_t>(location->line),
                                     static_cast<uint32_t>(location->column),
                                     static_cast<uint32_t>(location->offset));
    }

    Symbol* sym =
        symbol_table_define(resolver->symbols, name, SYMBOL_STRUCT, SYMBOL_FLAG_NONE, loc);
    if (!sym) {
        return nullptr;
    }

    if (resolver->types) {
        // Register a forward struct type so field/type resolution can reference it.
        Type* struct_type =
            type_struct(resolver->types, struct_decl->name, struct_decl->name_length, nullptr, 0);
        if (struct_type) {
            symbol_set_type(sym, struct_type);
        }
    }

    return sym;
}

// ============================================================================
// Resolver Initialization
// ============================================================================

bool resolver_init(Resolver* resolver, SymbolTable* symbols, TypeContext* types, Arena* arena) {
    if (!resolver || !arena) {
        return false;
    }

    memset(resolver, 0, sizeof(Resolver));
    resolver->symbols = symbols;
    resolver->types = types;
    resolver->arena = arena;

    // Default options
    resolver->strict_shadowing = false;
    resolver->require_declarations = true;
    resolver->allow_forward_refs = true;

    return true;
}

void resolver_destroy(Resolver* resolver) {
    if (!resolver) {
        return;
    }
    // All allocations are in arena, nothing to free manually
    memset(resolver, 0, sizeof(Resolver));
}

void resolver_reset(Resolver* resolver) {
    if (!resolver) {
        return;
    }

    // Keep configuration
    SymbolTable* symbols = resolver->symbols;
    TypeContext* types = resolver->types;
    Arena* arena = resolver->arena;
    bool const strict = resolver->strict_shadowing;
    bool const require = resolver->require_declarations;
    bool const forward = resolver->allow_forward_refs;

    memset(resolver, 0, sizeof(Resolver));

    resolver->symbols = symbols;
    resolver->types = types;
    resolver->arena = arena;
    resolver->strict_shadowing = strict;
    resolver->require_declarations = require;
    resolver->allow_forward_refs = forward;
}

// ============================================================================
// Name Resolution
// ============================================================================

ResolveResult resolver_resolve_variable(Resolver* resolver, const char* name) {
    if (!resolver || !name) {
        return make_error(RESOLVE_ERR_INTERNAL, "Invalid resolver or name");
    }

    resolver->total_lookups++;

    if (!resolver->symbols) {
        return make_error(RESOLVE_ERR_INTERNAL, "No symbol table");
    }

    Symbol* sym = symbol_table_lookup(resolver->symbols, name);
    if (!sym) {
        return make_error(RESOLVE_ERR_UNDEFINED_VAR, "Undefined variable");
    }

    // Check if it's actually a variable
    if (sym->kind != SYMBOL_VARIABLE && sym->kind != SYMBOL_PARAMETER &&
        sym->kind != SYMBOL_CONSTANT) {
        return make_error(RESOLVE_ERR_NOT_A_VARIABLE, "Symbol is not a variable");
    }

    // Check visibility
    if (!resolver_check_visibility(resolver, sym)) {
        return make_error(RESOLVE_ERR_VISIBILITY,
                          "Symbol is not accessible due to visibility restrictions");
    }

    resolver->variables_resolved++;

    return make_success(sym);
}

ResolveResult resolver_resolve_function(Resolver* resolver, const char* name) {
    if (!resolver || !name) {
        return make_error(RESOLVE_ERR_INTERNAL, "Invalid resolver or name");
    }

    resolver->total_lookups++;

    if (!resolver->symbols) {
        return make_error(RESOLVE_ERR_INTERNAL, "No symbol table");
    }

    Symbol* sym = symbol_table_lookup(resolver->symbols, name);
    if (!sym) {
        return make_error(RESOLVE_ERR_UNDEFINED_FUNC, "Undefined function");
    }

    // Check if it's actually a function
    if (sym->kind != SYMBOL_FUNCTION) {
        return make_error(RESOLVE_ERR_NOT_A_FUNCTION, "Symbol is not a function");
    }

    // Check visibility
    if (!resolver_check_visibility(resolver, sym)) {
        return make_error(RESOLVE_ERR_VISIBILITY,
                          "Symbol is not accessible due to visibility restrictions");
    }

    resolver->functions_resolved++;

    return make_success(sym);
}

ResolveResult resolver_resolve_type(Resolver* resolver, const char* name, size_t name_length) {
    if (!resolver || !name) {
        return make_error(RESOLVE_ERR_INTERNAL, "Invalid resolver or name");
    }

    resolver->total_lookups++;

    if (!resolver->types) {
        return make_error(RESOLVE_ERR_INTERNAL, "No type context");
    }

    // Check primitive types first
    if (name_length == 3 && strncmp(name, "int", 3) == 0) {
        resolver->types_resolved++;
        return make_type_result(type_int(resolver->types));
    }
    if (name_length == 5 && strncmp(name, "float", 5) == 0) {
        resolver->types_resolved++;
        return make_type_result(type_float(resolver->types));
    }
    if (name_length == 4 && strncmp(name, "bool", 4) == 0) {
        resolver->types_resolved++;
        return make_type_result(type_bool(resolver->types));
    }
    if (name_length == 6 && strncmp(name, "string", 6) == 0) {
        resolver->types_resolved++;
        return make_type_result(type_string(resolver->types));
    }
    if (name_length == 4 && strncmp(name, "void", 4) == 0) {
        resolver->types_resolved++;
        return make_type_result(type_void(resolver->types));
    }
    if (name_length == 4 && strncmp(name, "null", 4) == 0) {
        resolver->types_resolved++;
        return make_type_result(type_null(resolver->types));
    }
    if (name_length == 3 && strncmp(name, "any", 3) == 0) {
        resolver->types_resolved++;
        return make_type_result(type_any(resolver->types));
    }
    if (name_length == 6 && strncmp(name, "object", 6) == 0) {
        resolver->types_resolved++;
        return make_type_result(type_object(resolver->types));
    }
    if (name_length == 5 && strncmp(name, "never", 5) == 0) {
        resolver->types_resolved++;
        return make_type_result(type_never(resolver->types));
    }

    // Look up in symbol table
    if (resolver->symbols) {
        // Create null-terminated string for lookup
        char* name_copy = static_cast<char*>(arena_alloc(resolver->arena, name_length + 1));
        if (name_copy) {
            memcpy(name_copy, name, name_length);
            name_copy[name_length] = '\0';

            Symbol* sym = symbol_table_lookup(resolver->symbols, name_copy);
            if (sym && (sym->kind == SYMBOL_TYPE || sym->kind == SYMBOL_STRUCT) && sym->type) {
                resolver->types_resolved++;
                return make_type_result(sym->type);
            }
        }
    }

    return make_error(RESOLVE_ERR_UNDEFINED_TYPE, "Undefined type");
}

ResolveResult resolver_resolve_identifier(Resolver* resolver, const char* name) {
    if (!resolver || !name) {
        return make_error(RESOLVE_ERR_INTERNAL, "Invalid resolver or name");
    }

    resolver->total_lookups++;

    if (!resolver->symbols) {
        return make_error(RESOLVE_ERR_INTERNAL, "No symbol table");
    }

    Symbol* sym = symbol_table_lookup(resolver->symbols, name);
    if (!sym) {
        return make_error(RESOLVE_ERR_UNDEFINED_VAR, "Undefined identifier");
    }

    // Check visibility
    if (!resolver_check_visibility(resolver, sym)) {
        return make_error(RESOLVE_ERR_VISIBILITY,
                          "Symbol is not accessible due to visibility restrictions");
    }


    // Update appropriate counter
    switch (sym->kind) {
        case SYMBOL_VARIABLE:
        case SYMBOL_PARAMETER:
        case SYMBOL_CONSTANT:
            resolver->variables_resolved++;
            break;
        case SYMBOL_FUNCTION:
            resolver->functions_resolved++;
            break;
        case SYMBOL_TYPE:
        case SYMBOL_STRUCT:
            resolver->types_resolved++;
            break;
        default:
            break;
    }

    return make_success(sym);
}

ResolveResult resolver_resolve_qualified(Resolver* resolver, const char** parts,
                                         size_t part_count) {
    if (!resolver || !parts || part_count == 0) {
        return make_error(RESOLVE_ERR_INTERNAL, "Invalid arguments");
    }

    resolver->total_lookups++;

    // Proper module resolution:
    // For qualified names like "std.io.println", we need to resolve each part
    // and navigate through module symbols to find the final target.

    if (part_count == 1) {
        // Simple identifier, just resolve directly
        return resolver_resolve_identifier(resolver, parts[0]);
    }

    // Build a mangled name from all parts (e.g., "std::io::println" or "std.io.println")
    // This approach works with a flat symbol table that uses mangled names
    size_t total_len = 0;
    for (size_t i = 0; i < part_count; i++) {
        total_len += strlen(parts[i]);
        if (i < part_count - 1) {
            total_len += 2;  // "::" separator
        }
    }

    char* mangled = static_cast<char*>(arena_alloc(resolver->arena, total_len + 1));
    if (!mangled) {
        return make_error(RESOLVE_ERR_INTERNAL, "Allocation failed");
    }

    char* p = mangled;
    for (size_t i = 0; i < part_count; i++) {
        size_t const len = strlen(parts[i]);
        memcpy(p, parts[i], len);
        p += len;
        if (i < part_count - 1) {
            *p++ = ':';
            *p++ = ':';
        }
    }
    *p = '\0';

    // Try to find the mangled name in the symbol table
    Symbol* sym = symbol_table_lookup(resolver->symbols, mangled);

    if (sym) {

        // Update statistics
        switch (sym->kind) {
            case SYMBOL_VARIABLE:
            case SYMBOL_PARAMETER:
            case SYMBOL_CONSTANT:
                resolver->variables_resolved++;
                break;
            case SYMBOL_FUNCTION:
                resolver->functions_resolved++;
                break;
            case SYMBOL_TYPE:
            case SYMBOL_STRUCT:
                resolver->types_resolved++;
                break;
            default:
                break;
        }

        return make_success(sym);
    }

    // Try alternative: First resolve the module, then look up in module scope
    Symbol const* module = symbol_table_lookup(resolver->symbols, parts[0]);
    if (!module) {
        return make_error(RESOLVE_ERR_UNDEFINED_VAR, "Undefined module or identifier");
    }

    if (module->kind != SYMBOL_MODULE) {
        // Not a module - might be struct member access like "Point.origin"
        // Try to resolve as a type with static member
        if (module->kind == SYMBOL_STRUCT || module->kind == SYMBOL_ENUM) {
            // For static members, look up "TypeName::memberName"
            char static_name[256];
            snprintf(static_name, sizeof(static_name), "%s::%s", parts[0], parts[part_count - 1]);
            sym = symbol_table_lookup(resolver->symbols, static_name);
            if (sym) {
                return make_success(sym);
            }
        }
        return make_error(RESOLVE_ERR_UNDEFINED_VAR, "Cannot resolve qualified name");
    }

    // Module found - for now, fall back to final identifier resolution
    // Full module system would maintain separate symbol tables per module
    return resolver_resolve_identifier(resolver, parts[part_count - 1]);
}

// ============================================================================
// Declaration Registration
// ============================================================================

Symbol* resolver_register_variable(Resolver* resolver, const char* name, Type* type,
                                   bool is_mutable, uint32_t line, uint32_t column) {
    if (!resolver || !name || !resolver->symbols) {
        return nullptr;
    }

    // Check for redefinition in current scope
    if (symbol_table_has_local(resolver->symbols, name)) {
        resolver_add_error(resolver, RESOLVE_ERR_DUPLICATE_VAR, RESOLVE_SEVERITY_ERROR, name,
                           "Variable already defined in this scope", line, column);
        return nullptr;
    }

    // Check for shadowing
    if (resolver->strict_shadowing && symbol_table_has(resolver->symbols, name)) {
        resolver_add_error(resolver, RESOLVE_ERR_SHADOWING, RESOLVE_SEVERITY_WARNING, name,
                           "Variable shadows outer scope variable", line, column);
    }

    SourceLocation const loc = {nullptr, line, column, 0};
    uint32_t flags = SYMBOL_FLAG_INITIALIZED;
    if (is_mutable) {
        flags |= SYMBOL_FLAG_MUTABLE;
    }

    Symbol* sym = symbol_table_define(resolver->symbols, name, SYMBOL_VARIABLE, flags, loc);
    if (sym && type) {
        symbol_set_type(sym, type);
    }

    return sym;
}

Symbol* resolver_register_function(Resolver* resolver, const char* name, Type* type, uint32_t line,
                                   uint32_t column) {
    if (!resolver || !name || !resolver->symbols) {
        return nullptr;
    }

    // Check for redefinition
    if (symbol_table_has_local(resolver->symbols, name)) {
        resolver_add_error(resolver, RESOLVE_ERR_DUPLICATE_FUNC, RESOLVE_SEVERITY_ERROR, name,
                           "Function already defined", line, column);
        return nullptr;
    }

    SourceLocation const loc = {nullptr, line, column, 0};
    Symbol* sym =
        symbol_table_define(resolver->symbols, name, SYMBOL_FUNCTION, SYMBOL_FLAG_NONE, loc);
    if (sym && type) {
        symbol_set_type(sym, type);
    }

    return sym;
}

Symbol* resolver_register_type(Resolver* resolver, const char* name, Type* type, uint32_t line,
                               uint32_t column) {
    if (!resolver || !name || !resolver->symbols) {
        return nullptr;
    }

    // Check for redefinition
    if (symbol_table_has_local(resolver->symbols, name)) {
        resolver_add_error(resolver, RESOLVE_ERR_DUPLICATE_TYPE, RESOLVE_SEVERITY_ERROR, name,
                           "Type already defined", line, column);
        return nullptr;
    }

    SourceLocation const loc = {nullptr, line, column, 0};
    Symbol* sym = symbol_table_define(resolver->symbols, name, SYMBOL_TYPE, SYMBOL_FLAG_NONE, loc);
    if (sym && type) {
        symbol_set_type(sym, type);
    }

    return sym;
}

// ============================================================================
// Scope Management
// ============================================================================

Scope* resolver_enter_scope(Resolver* resolver, int type, const char* name) {
    if (!resolver || !resolver->symbols) {
        return nullptr;
    }
    return symbol_table_enter_scope(resolver->symbols, (ScopeType)type, name);
}

void resolver_exit_scope(Resolver* resolver) {
    if (!resolver || !resolver->symbols) {
        return;
    }
    symbol_table_exit_scope(resolver->symbols);
}

Scope* resolver_current_scope(const Resolver* resolver) {
    if (!resolver || !resolver->symbols) {
        return nullptr;
    }
    return symbol_table_current_scope(resolver->symbols);
}

// ============================================================================
// Error Handling
// ============================================================================

bool resolver_has_errors(const Resolver* resolver) {
    return (resolver != nullptr) && resolver->error_count > 0;
}

bool resolver_has_warnings(const Resolver* resolver) {
    return (resolver != nullptr) && resolver->warning_count > 0;
}

size_t resolver_error_count(const Resolver* resolver) {
    return resolver ? resolver->error_count : 0;
}

size_t resolver_warning_count(const Resolver* resolver) {
    return resolver ? resolver->warning_count : 0;
}

const ResolveError* resolver_first_error(const Resolver* resolver) {
    return resolver ? resolver->errors : nullptr;
}

void resolver_print_errors(const Resolver* resolver) {
    if (!resolver) {
        return;
    }

    for (ResolveError const* err = resolver->errors; err; err = err->next) {
        const char* severity = resolve_severity_name(err->severity);
        fprintf(stderr, "%s: %s", severity, err->message);
        if (err->name) {
            fprintf(stderr, " '%s'", err->name);
        }
        if (err->line > 0) {
            fprintf(stderr, " at line %u", err->line);
            if (err->column > 0) {
                fprintf(stderr, ", column %u", err->column);
            }
        }
        fprintf(stderr, "\n");
    }
}

void resolver_add_error(Resolver* resolver, ResolveErrorCode code, ResolveErrorSeverity severity,
                        const char* name, const char* message, uint32_t line, uint32_t column) {
    if (!resolver) {
        return;
    }

    ResolveError* err = alloc_error(resolver);
    if (!err) {
        return;
    }

    err->code = code;
    err->severity = severity;
    err->name = name;
    err->message = message;
    err->line = line;
    err->column = column;

    add_error_to_list(resolver, err);
}

// ============================================================================
// Statistics
// ============================================================================

void resolver_print_stats(const Resolver* resolver) {
    if (!resolver) {
        return;
    }

    printf("Resolver Statistics:\n");
    printf("  Total lookups:        %zu\n", resolver->total_lookups);
    printf("  Variables resolved:   %zu\n", resolver->variables_resolved);
    printf("  Functions resolved:   %zu\n", resolver->functions_resolved);
    printf("  Types resolved:       %zu\n", resolver->types_resolved);
    printf("  Errors:               %zu\n", resolver->error_count);
    printf("  Warnings:             %zu\n", resolver->warning_count);
}

void resolver_reset_stats(Resolver* resolver) {
    if (!resolver) {
        return;
    }

    resolver->variables_resolved = 0;
    resolver->functions_resolved = 0;
    resolver->types_resolved = 0;
    resolver->total_lookups = 0;
}

// ============================================================================
// Utility Functions
// ============================================================================

const char* resolve_error_name(ResolveErrorCode code) {
    switch (code) {
        case RESOLVE_OK:
            return "OK";
        case RESOLVE_ERR_UNDEFINED_VAR:
            return "UNDEFINED_VARIABLE";
        case RESOLVE_ERR_UNDEFINED_FUNC:
            return "UNDEFINED_FUNCTION";
        case RESOLVE_ERR_UNDEFINED_TYPE:
            return "UNDEFINED_TYPE";
        case RESOLVE_ERR_DUPLICATE_VAR:
            return "DUPLICATE_VARIABLE";
        case RESOLVE_ERR_DUPLICATE_FUNC:
            return "DUPLICATE_FUNCTION";
        case RESOLVE_ERR_DUPLICATE_TYPE:
            return "DUPLICATE_TYPE";
        case RESOLVE_ERR_NOT_A_TYPE:
            return "NOT_A_TYPE";
        case RESOLVE_ERR_NOT_A_FUNCTION:
            return "NOT_A_FUNCTION";
        case RESOLVE_ERR_NOT_A_VARIABLE:
            return "NOT_A_VARIABLE";
        case RESOLVE_ERR_FORWARD_REF:
            return "INVALID_FORWARD_REF";
        case RESOLVE_ERR_SHADOWING:
            return "SHADOWING";
        case RESOLVE_ERR_UNUSED:
            return "UNUSED";
        case RESOLVE_ERR_INTERNAL:
            return "INTERNAL_ERROR";
        default:
            return "UNKNOWN";
    }
}

const char* resolve_severity_name(ResolveErrorSeverity severity) {
    switch (severity) {
        case RESOLVE_SEVERITY_ERROR:
            return "error";
        case RESOLVE_SEVERITY_WARNING:
            return "warning";
        case RESOLVE_SEVERITY_INFO:
            return "info";
        default:
            return "unknown";
    }
}

// ============================================================================
// AST Resolution - Full Implementation
// ============================================================================

static void resolver_register_pattern_bindings(Resolver* resolver, const ASTPattern* pattern) {
    if (!resolver || !pattern) {
        return;
    }

    uint32_t const line = (uint32_t)pattern->location.line;
    uint32_t const column = (uint32_t)pattern->location.column;
    switch (pattern->kind) {
        case PATTERN_IDENTIFIER:
            resolver_register_variable(resolver, pattern->as.identifier.name, nullptr,
                                       pattern->as.identifier.is_mutable, line, column);
            break;

        case PATTERN_ARRAY:
        case PATTERN_TUPLE:
            for (size_t i = 0; i < pattern->as.array.element_count; i++) {
                resolver_register_pattern_bindings(resolver, pattern->as.array.elements[i]);
            }
            resolver_register_pattern_bindings(resolver, pattern->as.array.rest);
            break;

        case PATTERN_STRUCT:
            for (size_t i = 0; i < pattern->as.struct_pattern.field_count; i++) {
                const ASTPatternField* field = &pattern->as.struct_pattern.fields[i];
                if (field->pattern) {
                    resolver_register_pattern_bindings(resolver, field->pattern);
                } else if (field->name && field->name_length > 0) {
                    resolver_register_variable(resolver, field->name, nullptr, false, line, column);
                }
            }
            resolver_register_pattern_bindings(resolver, pattern->as.struct_pattern.rest);
            break;

        case PATTERN_VARIANT:
            resolver_register_pattern_bindings(resolver, pattern->as.variant.inner);
            break;

        case PATTERN_GUARD:
            resolver_register_pattern_bindings(resolver, pattern->as.guard.pattern);
            break;

        case PATTERN_OR:
            if (pattern->as.or_pattern.pattern_count > 0) {
                resolver_register_pattern_bindings(resolver,
                                                   pattern->as.or_pattern.patterns[0]);
            }
            break;

        case PATTERN_WILDCARD:
        case PATTERN_LITERAL:
        case PATTERN_RANGE:
            break;
    }
}

bool resolver_resolve_expr(Resolver* resolver, ASTExpr* expr) { // NOLINT(readability-function-size): expression resolution is one exhaustive AST-kind dispatch with shared scope state.
    if (!resolver || !expr) {
        return true;  // nullptr is OK
    }

    switch (expr->type) {
        case EXPR_INTEGER:
        case EXPR_FLOAT:
        case EXPR_STRING:
        case EXPR_BOOL:
        case EXPR_NULL:
            // Literals don't need resolution
            return true;

        case EXPR_IDENTIFIER: {
            // Resolve identifier to symbol
            const char* name = expr->as.identifier.name;
            ResolveResult const result = resolver_resolve_identifier(resolver, name);
            if (!result.success) {
                resolver_add_error(resolver, RESOLVE_ERR_UNDEFINED_VAR, RESOLVE_SEVERITY_ERROR,
                                   name, "Undefined identifier", expr->location.line,
                                   expr->location.column);
                return false;
            }
            return true;
        }

        case EXPR_BINARY: {
            // Resolve both operands
            bool const left_ok = resolver_resolve_expr(resolver, expr->as.binary.left);
            bool const right_ok = resolver_resolve_expr(resolver, expr->as.binary.right);
            return left_ok && right_ok;
        }

        case EXPR_UNARY:
            return resolver_resolve_expr(resolver, expr->as.unary.operand);

        case EXPR_TERNARY: {
            bool const cond_ok = resolver_resolve_expr(resolver, expr->as.ternary.condition);
            bool const then_ok = resolver_resolve_expr(resolver, expr->as.ternary.then_expr);
            bool const else_ok = resolver_resolve_expr(resolver, expr->as.ternary.else_expr);
            return cond_ok && then_ok && else_ok;
        }

        case EXPR_GROUPING:
            return resolver_resolve_expr(resolver, expr->as.grouping.expr);

        case EXPR_CALL: {
            // Resolve callee and all arguments
            bool const callee_ok = resolve_qualified_activity_callee(
                resolver, expr->as.call.callee) ||
                resolver_resolve_expr(resolver, expr->as.call.callee);
            bool args_ok = true;
            for (size_t i = 0; i < expr->as.call.arg_count; i++) {
                if (!resolver_resolve_expr(resolver, expr->as.call.arguments[i])) {
                    args_ok = false;
                }
            }
            if (expr->as.call.workflow_with_expr != nullptr &&
                !resolver_resolve_expr(resolver, expr->as.call.workflow_with_expr)) {
                args_ok = false;
            }
            return callee_ok && args_ok;
        }

        case EXPR_INDEX: {
            bool const array_ok = resolver_resolve_expr(resolver, expr->as.index.array);
            bool const index_ok = resolver_resolve_expr(resolver, expr->as.index.index);
            return array_ok && index_ok;
        }

        case EXPR_MEMBER: {
            // Resolve object, member is resolved at type-check time
            return resolver_resolve_expr(resolver, expr->as.member.object);
        }

        case EXPR_SCOPE_ACCESS: {
            // Resolve object for scope access (::)
            // The actual namespace::member resolution happens in type checking
            return resolver_resolve_expr(resolver, expr->as.scope.object);
        }

        case EXPR_ARRAY: {
            bool ok = true;
            for (size_t i = 0; i < expr->as.array.count; i++) {
                if (!resolver_resolve_expr(resolver, expr->as.array.elements[i])) {
                    ok = false;
                }
            }
            return ok;
        }

        case EXPR_OBJECT: {
            bool ok = true;
            for (size_t i = 0; i < expr->as.object_lit.field_count; i++) {
                if (!resolver_resolve_expr(resolver, expr->as.object_lit.fields[i].value)) {
                    ok = false;
                }
            }
            return ok;
        }

        case EXPR_STRUCT: {
            // Resolve type name and field values
            if (expr->as.struct_lit.type_name) {
                ResolveResult const result = resolver_resolve_type(
                    resolver, expr->as.struct_lit.type_name, expr->as.struct_lit.type_name_length);
                if (!result.success) {
                    resolver_add_error(resolver, RESOLVE_ERR_UNDEFINED_TYPE, RESOLVE_SEVERITY_ERROR,
                                       expr->as.struct_lit.type_name, "Undefined struct type",
                                       expr->location.line, expr->location.column);
                    return false;
                }
            }
            bool ok = true;
            for (size_t i = 0; i < expr->as.struct_lit.field_count; i++) {
                if (!resolver_resolve_expr(resolver, expr->as.struct_lit.fields[i].value)) {
                    ok = false;
                }
            }
            return ok;
        }

        case EXPR_ASSIGNMENT: {
            bool const target_ok = resolver_resolve_expr(resolver, expr->as.assign.target);
            bool const value_ok = resolver_resolve_expr(resolver, expr->as.assign.value);
            return target_ok && value_ok;
        }

        case EXPR_LAMBDA: {
            // Enter new scope for lambda parameters
            resolver_enter_scope(resolver, 0, "lambda");

            // Register lambda parameters (parameters are implicitly immutable)
            for (size_t i = 0; i < expr->as.lambda.param_count; i++) {
                ASTParam const* param = &expr->as.lambda.params[i];
                resolver_register_variable(resolver, param->name, nullptr,
                                           false,  // lambda params are immutable by default
                                           expr->location.line, expr->location.column);
            }

            // Resolve lambda body
            bool body_ok = true;
            if (expr->as.lambda.is_expression && expr->as.lambda.body_expr) {
                body_ok = resolver_resolve_expr(resolver, expr->as.lambda.body_expr);
            } else if (expr->as.lambda.body_block) {
                body_ok = resolver_resolve_stmt(resolver, expr->as.lambda.body_block);
            }

            resolver_exit_scope(resolver);
            return body_ok;
        }

        case EXPR_MATCH: {
            // Resolve match subject expression
            bool const expr_ok = resolver_resolve_expr(resolver, expr->as.match.subject);
            bool arms_ok = true;

            for (size_t i = 0; i < expr->as.match.arm_count; i++) {
                ASTMatchArm const* arm = &expr->as.match.arms[i];

                // Enter scope for pattern bindings
                resolver_enter_scope(resolver, 0, "match_arm");

                resolver_register_pattern_bindings(resolver, arm->pattern);

                if (arm->pattern && arm->pattern->kind == PATTERN_GUARD &&
                    arm->pattern->as.guard.condition &&
                    !resolver_resolve_expr(resolver, arm->pattern->as.guard.condition)) {
                    arms_ok = false;
                }

                if (!arm->is_block && arm->value) {
                    if (!resolver_resolve_expr(resolver, arm->value)) {
                        arms_ok = false;
                    }
                } else if (arm->is_block && arm->body) {
                    if (!resolver_resolve_stmt(resolver, arm->body)) {
                        arms_ok = false;
                    }
                }

                resolver_exit_scope(resolver);
            }
            return expr_ok && arms_ok;
        }

        case EXPR_CAST:
            return resolver_resolve_expr(resolver, expr->as.cast.operand);

        case EXPR_INTERPOLATED: {
            bool ok = true;
            for (size_t i = 0; i < expr->as.interpolated.part_count; i++) {
                // is_literal=false means it's an expression part
                if (!expr->as.interpolated.parts[i].is_literal) {
                    if (!resolver_resolve_expr(resolver, expr->as.interpolated.parts[i].as.expr)) {
                        ok = false;
                    }
                }
            }
            return ok;
        }

        case EXPR_COMPTIME:
            // Compile-time expressions resolve their body block or expression
            if (expr->as.comptime.is_block && expr->as.comptime.block) {
                return resolver_resolve_stmt(resolver, expr->as.comptime.block);
            } else if (expr->as.comptime.expr) {
                return resolver_resolve_expr(resolver, expr->as.comptime.expr);
            }
            return true;

        case EXPR_MACRO_CALL:
            // Macro resolution happens during macro expansion
            return true;

        case EXPR_DESTRUCT_ASSIGN:
            // Destructuring assignment
            return resolver_resolve_expr(resolver, expr->as.destruct_assign.value);

        default:
            return true;
    }
}

bool resolver_resolve_stmt(Resolver* resolver, ASTStmt* stmt) {
    if (!resolver || !stmt) {
        return true;
    }

    switch (stmt->type) {
        case STMT_EXPRESSION:
            return resolver_resolve_expr(resolver, stmt->as.expression.expr);

        case STMT_BLOCK: {
            resolver_enter_scope(resolver, 0, "block");
            bool ok = true;
            if (stmt->as.block.workflow_control == AST_WORKFLOW_CONTROL_MAP ||
                stmt->as.block.workflow_control == AST_WORKFLOW_CONTROL_FOR_EACH) {
                const size_t item_length = stmt->as.block.workflow_item_name_length;
                if (stmt->as.block.workflow_item_name == nullptr || item_length == 0 ||
                    item_length >= 256) {
                    ok = false;
                } else {
                    char item_name[256];
                    memcpy(item_name, stmt->as.block.workflow_item_name, item_length);
                    item_name[item_length] = '\0';
                    if (resolver_register_variable(resolver, item_name, type_any(resolver->types),
                                                   false, static_cast<uint32_t>(stmt->location.line),
                                                   static_cast<uint32_t>(stmt->location.column)) == nullptr) {
                        ok = false;
                    }
                }
            }
            for (size_t i = 0; i < stmt->as.block.count; i++) {
                if (!resolver_resolve_stmt(resolver, stmt->as.block.statements[i])) {
                    ok = false;
                }
            }
            resolver_exit_scope(resolver);
            if (ok && (stmt->as.block.workflow_control == AST_WORKFLOW_CONTROL_MAP ||
                       stmt->as.block.workflow_control == AST_WORKFLOW_CONTROL_REDUCE ||
                       stmt->as.block.workflow_control == AST_WORKFLOW_CONTROL_CHOOSE) &&
                stmt->as.block.workflow_result_name != nullptr &&
                stmt->as.block.workflow_result_name_length > 0) {
                char result_name[256];
                const size_t result_length = stmt->as.block.workflow_result_name_length;
                if (result_length >= sizeof(result_name)) {
                    ok = false;
                } else {
                    memcpy(result_name, stmt->as.block.workflow_result_name, result_length);
                    result_name[result_length] = '\0';
                    if (resolver_register_variable(
                            resolver, result_name, type_any(resolver->types), false,
                            static_cast<uint32_t>(stmt->location.line),
                            static_cast<uint32_t>(stmt->location.column)) == nullptr) {
                        ok = false;
                    }
                }
            }
            return ok;
        }

        case STMT_IF: {
            bool const cond_ok = resolver_resolve_expr(resolver, stmt->as.if_stmt.condition);
            bool const then_ok = resolver_resolve_stmt(resolver, stmt->as.if_stmt.then_branch);
            bool else_ok = true;
            if (stmt->as.if_stmt.else_branch) {
                else_ok = resolver_resolve_stmt(resolver, stmt->as.if_stmt.else_branch);
            }
            return cond_ok && then_ok && else_ok;
        }

        case STMT_WHILE: {
            bool const cond_ok = resolver_resolve_expr(resolver, stmt->as.while_stmt.condition);
            bool const body_ok = resolver_resolve_stmt(resolver, stmt->as.while_stmt.body);
            return cond_ok && body_ok;
        }

        case STMT_FOR: {
            // For loop creates its own scope for the loop variable
            resolver_enter_scope(resolver, 0, "for");

            bool init_ok = true;
            if (stmt->as.for_stmt.init) {
                init_ok = resolver_resolve_stmt(resolver, stmt->as.for_stmt.init);
            }

            bool cond_ok = true;
            if (stmt->as.for_stmt.condition) {
                cond_ok = resolver_resolve_expr(resolver, stmt->as.for_stmt.condition);
            }

            bool incr_ok = true;
            if (stmt->as.for_stmt.increment) {
                incr_ok = resolver_resolve_expr(resolver, stmt->as.for_stmt.increment);
            }

            bool const body_ok = resolver_resolve_stmt(resolver, stmt->as.for_stmt.body);

            resolver_exit_scope(resolver);
            return init_ok && cond_ok && incr_ok && body_ok;
        }

        case STMT_RETURN:
            if (stmt->as.return_stmt.value) {
                return resolver_resolve_expr(resolver, stmt->as.return_stmt.value);
            }
            return true;

        case STMT_THROW:
            if (stmt->as.throw_stmt.value) {
                return resolver_resolve_expr(resolver, stmt->as.throw_stmt.value);
            }
            return true;

        case STMT_TRY: {
            bool ok = true;

            // Resolve try body
            if (stmt->as.try_catch.try_body) {
                ok = resolver_resolve_stmt(resolver, stmt->as.try_catch.try_body) && ok;
            }

            // Resolve catch clauses
            for (size_t i = 0; i < stmt->as.try_catch.catch_count; i++) {
                ASTCatchClause const* catch_clause = &stmt->as.try_catch.catch_clauses[i];

                // Enter scope for catch block
                resolver_enter_scope(resolver, SCOPE_BLOCK, "catch");

                // Define exception variable and resolve its type if specified
                if (catch_clause->var_name && catch_clause->var_name_length > 0) {
                    // Create null-terminated name
                    char* var_name = static_cast<char*>(
                        arena_alloc(resolver->arena, catch_clause->var_name_length + 1));
                    if (var_name) {
                        memcpy(var_name, catch_clause->var_name, catch_clause->var_name_length);
                        var_name[catch_clause->var_name_length] = '\0';

                        // Determine exception type
                        Type* exception_type = type_any(resolver->types);  // default
                        if (catch_clause->type_name && catch_clause->type_name_length > 0) {
                            ResolveResult const type_result = resolver_resolve_type(
                                resolver, catch_clause->type_name, catch_clause->type_name_length);
                            if (type_result.success && type_result.type) {
                                exception_type = type_result.type;
                            }
                        }

                        // Define the variable in catch scope
                        SourceLocation const loc{};
                        Symbol* sym =
                            symbol_table_define(resolver->symbols, var_name, SYMBOL_VARIABLE,
                                                SYMBOL_FLAG_INITIALIZED, loc);
                        if (sym) {
                            symbol_set_type(sym, exception_type);
                        }
                    }
                }

                // Resolve catch body
                if (catch_clause->body) {
                    ok = resolver_resolve_stmt(resolver, catch_clause->body) && ok;
                }

                resolver_exit_scope(resolver);
            }

            // Resolve finally body
            if (stmt->as.try_catch.finally_body) {
                ok = resolver_resolve_stmt(resolver, stmt->as.try_catch.finally_body) && ok;
            }

            return ok;
        }

        case STMT_BREAK:
        case STMT_CONTINUE:
        case STMT_DEFER:
            return resolver_resolve_stmt(resolver, stmt->as.defer_stmt.stmt);

        case STMT_EMPTY:
            return true;

        case STMT_COMPTIME:
            return resolver_resolve_stmt(resolver, stmt->as.comptime.body);

        case STMT_DECL:
            return resolver_resolve_decl(resolver, stmt->as.decl_stmt.decl);

        default:
            return true;
    }
}

bool resolver_resolve_decl(Resolver* resolver, ASTDecl* decl) {
    if (!resolver || !decl) {
        return true;
    }

    switch (decl->type) {
        case DECL_VARIABLE: {
            // Resolve initializer first (before variable is in scope)
            bool init_ok = true;
            if (decl->as.var.initializer) {
                init_ok = resolver_resolve_expr(resolver, decl->as.var.initializer);
            }

            // Resolve type annotation if present
            Type* var_type = nullptr;
            if (decl->as.var.type_name) {
                ResolveResult const type_result = resolver_resolve_type(
                    resolver, decl->as.var.type_name, decl->as.var.type_name_length);
                if (!type_result.success) {
                    resolver_add_error(resolver, RESOLVE_ERR_UNDEFINED_TYPE, RESOLVE_SEVERITY_ERROR,
                                       decl->as.var.type_name, "Undefined type",
                                       decl->location.line, decl->location.column);
                    return false;
                }
                var_type = type_result.type;
            }

            // Register the variable
            Symbol const* sym = resolver_register_variable(
                resolver, decl->as.var.name, var_type, decl->as.var.is_mutable, decl->location.line,
                decl->location.column);
            return init_ok && (sym != nullptr);
        }

        case DECL_FUNCTION: {
            // Register function before resolving body (allows recursion)
            Symbol const* func_sym =
                resolver_register_function(resolver, decl->as.func.name,
                                           nullptr,  // Type computed later
                                           decl->location.line, decl->location.column);
            if (!func_sym) {
                return false;
            }

            // Enter function scope
            resolver_enter_scope(resolver, 0, "function");

            // Register parameters
            for (size_t i = 0; i < decl->as.func.param_count; i++) {
                ASTParam const* param = &decl->as.func.params[i];
                Type* param_type = nullptr;
                if (param->type_name) {
                    ResolveResult const type_result =
                        resolver_resolve_type(resolver, param->type_name, param->type_name_length);
                    if (type_result.success) {
                        param_type = type_result.type;
                    }
                }
                // Function parameters are immutable by default
                resolver_register_variable(resolver, param->name, param_type, false,
                                           decl->location.line, decl->location.column);
            }

            // Resolve function body
            bool body_ok = true;
            if (decl->as.func.body) {
                body_ok = resolver_resolve_stmt(resolver, decl->as.func.body);
            }

            resolver_exit_scope(resolver);
            return body_ok;
        }

        case DECL_STRUCT: {
            // Ensure struct symbol is populated before resolving fields/methods.
            Symbol const* struct_sym =
                struct_def_add_to_symbol_table(resolver, &decl->as.struct_decl, &decl->location);
            if (!struct_sym) {
                return false;
            }

            // Resolve field types
            bool ok = true;
            for (size_t i = 0; i < decl->as.struct_decl.field_count; i++) {
                ASTStructFieldDecl const* field = &decl->as.struct_decl.fields[i];
                if (field->type_name) {
                    ResolveResult const result =
                        resolver_resolve_type(resolver, field->type_name, field->type_name_length);
                    if (!result.success) {
                        resolver_add_error(resolver, RESOLVE_ERR_UNDEFINED_TYPE,
                                           RESOLVE_SEVERITY_ERROR, field->type_name,
                                           "Undefined field type", decl->location.line,
                                           decl->location.column);
                        ok = false;
                    }
                }
                // Resolve default value if present
                if (field->default_value) {
                    if (!resolver_resolve_expr(resolver, field->default_value)) {
                        ok = false;
                    }
                }
            }

            // Resolve methods
            for (size_t i = 0; i < decl->as.struct_decl.method_count; i++) {
                if (!resolver_resolve_decl(resolver, decl->as.struct_decl.methods[i])) {
                    ok = false;
                }
            }

            return ok;
        }

        case DECL_DESTRUCTURE: {
            // Resolve the value first
            bool const value_ok = resolver_resolve_expr(resolver, decl->as.destruct.initializer);

            resolver_register_pattern_bindings(resolver, decl->as.destruct.pattern);

            return value_ok;
        }

        case DECL_MACRO:
            // Macros are processed separately during macro expansion.
        default:
            return true;
    }
}

bool resolver_resolve_program(Resolver* resolver, ASTProgram* program) {
    if (!resolver || !program) {
        return true;
    }

    bool ok = true;

    // First pass: collect all top-level declarations
    // This allows forward references to functions and types
    for (size_t i = 0; i < program->decl_count; i++) {
        ASTDecl* decl = program->declarations[i];
        if (!decl) {
            continue;
        }

        switch (decl->type) {
            case DECL_FUNCTION:
                // Pre-register functions for forward references
                resolver_register_function(resolver, decl->as.func.name, nullptr,
                                           decl->location.line, decl->location.column);
                break;
            case DECL_STRUCT:
                // Pre-register struct symbols so all field types can resolve.
                if (!struct_def_add_to_symbol_table(resolver, &decl->as.struct_decl,
                                                    &decl->location)) {
                    ok = false;
                }
                break;
            default:
                break;
        }
    }

    // Second pass: fully resolve all declarations
    for (size_t i = 0; i < program->decl_count; i++) {
        if (!resolver_resolve_decl(resolver, program->declarations[i])) {
            ok = false;
        }
    }

    // Resolve top-level statements
    for (size_t i = 0; i < program->stmt_count; i++) {
        if (!resolver_resolve_stmt(resolver, program->statements[i])) {
            ok = false;
        }
    }

    return ok;
}
// ============================================================================
// Visibility Checking
// ============================================================================

/**
 * @brief Helper to check if a module path is a parent of another
 * @param parent Parent path (e.g., "crate::foo")
 * @param child Child path (e.g., "crate::foo::bar")
 * @return true if parent is a parent/ancestor of child
 */
static bool is_parent_module(const char* parent, const char* child) {
    if (!parent || !child) {
        return false;
    }

    size_t const parent_len = strlen(parent);
    if (strncmp(parent, child, parent_len) != 0) {
        return false;
    }

    // Exact match or child has "::" after parent
    return child[parent_len] == '\0' || (child[parent_len] == ':' && child[parent_len + 1] == ':');
}

/**
 * @brief Helper to check if paths are in same crate
 * @param crate_name Crate name
 * @param path1 First module path
 * @param path2 Second module path
 * @return true if both paths start with crate_name
 */
static bool same_crate(const char* crate_name, const char* path1, const char* path2) {
    if (!crate_name) {
        return false;
    }
    if (!path1 || !path2) {
        return false;
    }

    size_t const crate_len = strlen(crate_name);

    bool const path1_in_crate =
        strncmp(path1, crate_name, crate_len) == 0 &&
        (path1[crate_len] == '\0' || (path1[crate_len] == ':' && path1[crate_len + 1] == ':'));

    bool const path2_in_crate =
        strncmp(path2, crate_name, crate_len) == 0 &&
        (path2[crate_len] == '\0' || (path2[crate_len] == ':' && path2[crate_len + 1] == ':'));

    return path1_in_crate && path2_in_crate;
}

/**
 * @brief Helper to check if current path is parent or descendant of target parent
 * @param parent_end Pointer to end of parent path (just before last ::)
 * @param symbol_path Full symbol path
 * @param current_path Current module path
 * @return true if current is parent or descendant of parent
 */
static bool matches_super_visibility(const char* parent_end, const char* symbol_path,
                                     const char* current_path) {
    if (!parent_end || !symbol_path || !current_path) {
        return false;
    }

    // Calculate parent path length
    size_t const parent_len = parent_end - symbol_path;
    if (parent_len == 0) {
        return false;
    }

    // Check if current path matches parent path
    if (strncmp(current_path, symbol_path, parent_len) != 0) {
        return false;
    }

    // Must be exact match or have :: after
    return current_path[parent_len] == '\0' ||
           (current_path[parent_len] == ':' && current_path[parent_len + 1] == ':');
}

bool resolver_check_visibility(const Resolver* resolver, const Symbol* symbol) {
    if (!resolver || !symbol) {
        return false;
    }

    // VISIBILITY_PUBLIC: always accessible
    if (symbol->visibility == VISIBILITY_PUBLIC) {
        return true;
    }

    // No module context means we're in the same module (for testing/simple cases)
    if (!resolver->current_module_path || !symbol->module_path) {
        // If no module context, only allow public and private in same scope
        return symbol->visibility == VISIBILITY_PUBLIC || symbol->visibility == VISIBILITY_PRIVATE;
    }

    const char* current_path = resolver->current_module_path;
    const char* symbol_path = symbol->module_path;

    switch (symbol->visibility) {
        case VISIBILITY_PRIVATE:
            // Only accessible within the same module
            return strcmp(current_path, symbol_path) == 0;

        case VISIBILITY_PUBLIC:
            // Already handled above
            return true;

        case VISIBILITY_CRATE:
            // Accessible anywhere within the same crate
            return same_crate(resolver->crate_name, current_path, symbol_path);

        case VISIBILITY_SUPER:
            // Accessible in parent module and its descendants
            {
                // Find last "::" in symbol_path
                const char* last_sep = nullptr;
                for (const char* p = symbol_path; *p; p++) {
                    if (p[0] == ':' && p[1] == ':') {
                        last_sep = p;
                    }
                }

                if (!last_sep) {
                    return false;
                }

                // Current module must be parent or descendant of parent
                return matches_super_visibility(last_sep, symbol_path, current_path);
            }

        case VISIBILITY_MODULE:
            // Accessible within specific module path
            if (!symbol->visibility_path) {
                return false;
            }

            // Current module must be the target module or its descendant
            return strcmp(current_path, symbol->visibility_path) == 0 ||
                   is_parent_module(symbol->visibility_path, current_path);

        default:
            return false;
    }
}

void resolver_set_current_module(Resolver* resolver, const char* module_path) {
    if (resolver) {
        resolver->current_module_path = module_path;
    }
}

void resolver_set_crate_name(Resolver* resolver, const char* crate_name) {
    if (resolver) {
        resolver->crate_name = crate_name;
    }
}

}  // namespace vj::semantic

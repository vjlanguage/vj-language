/**
 * @file resolver.h
 * @brief Name Resolution for vjlanguage
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 *
 * This header defines the name resolution system for semantic analysis.
 * The resolver is responsible for:
 * - Resolving variable references to their declarations
 * - Resolving function calls to their definitions
 * - Resolving type names to their type definitions
 * - Handling forward declarations
 * - Detecting undefined and duplicate identifiers
 */

#ifndef VJ_RESOLVER_HPP
#define VJ_RESOLVER_HPP

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include "vj/arena.hpp"
#include "vj/symbol_table.hpp"
#include "vj/type.hpp"
#include "vj/ast.hpp"

// ============================================================================
// Forward Declarations
// ============================================================================

// AST types are now available via ast.hpp include

// ============================================================================
// Resolution Error Codes
// ============================================================================

/**
 * @brief Error codes for name resolution
 */
enum ResolveErrorCode {
    RESOLVE_OK = 0,                  ///< No error
    RESOLVE_ERR_UNDEFINED_VAR,       ///< Variable not defined
    RESOLVE_ERR_UNDEFINED_FUNC,      ///< Function not defined
    RESOLVE_ERR_UNDEFINED_TYPE,      ///< Type not defined
    RESOLVE_ERR_DUPLICATE_VAR,       ///< Variable already defined in scope
    RESOLVE_ERR_DUPLICATE_FUNC,      ///< Function already defined
    RESOLVE_ERR_DUPLICATE_TYPE,      ///< Type already defined
    RESOLVE_ERR_NOT_A_TYPE,          ///< Symbol is not a type
    RESOLVE_ERR_NOT_A_FUNCTION,      ///< Symbol is not a function
    RESOLVE_ERR_NOT_A_VARIABLE,      ///< Symbol is not a variable
    RESOLVE_ERR_FORWARD_REF,         ///< Invalid forward reference
    RESOLVE_ERR_SHADOWING,           ///< Invalid shadowing (warning)
    RESOLVE_ERR_UNUSED,              ///< Unused symbol (warning)
    RESOLVE_ERR_VISIBILITY,          ///< Symbol not accessible due to visibility
    RESOLVE_ERR_INTERNAL,            ///< Internal resolver error
};

/**
 * @brief Resolution error severity levels
 */
enum ResolveErrorSeverity {
    RESOLVE_SEVERITY_ERROR,    ///< Hard error - compilation fails
    RESOLVE_SEVERITY_WARNING,  ///< Warning - compilation continues
    RESOLVE_SEVERITY_INFO,     ///< Informational message
};

// ============================================================================
// Resolution Result
// ============================================================================

/**
 * @brief Result of a name resolution attempt
 */
struct ResolveResult {
    bool success;                    ///< Whether resolution succeeded
    Symbol* symbol;                  ///< Resolved symbol (NULL on failure)
    Type* type;                      ///< Resolved type (for type lookups)
    ResolveErrorCode error_code;     ///< Error code if failed
    const char* error_message;       ///< Error message if failed
};

// ============================================================================
// Resolution Error
// ============================================================================

/**
 * @brief A single resolution error
 */
struct ResolveError {
    ResolveErrorCode code;           ///< Error code
    ResolveErrorSeverity severity;   ///< Severity level
    const char* message;             ///< Error message
    const char* name;                ///< Name that failed to resolve
    uint32_t line;                   ///< Line number
    uint32_t column;                 ///< Column number
    struct ResolveError* next;       ///< Next error in list
};

// ============================================================================
// Resolver Context
// ============================================================================

/**
 * @brief Name resolver context
 *
 * The resolver maintains state for name resolution during semantic analysis.
 */
struct Resolver {
    SymbolTable* symbols;            ///< Symbol table for lookups
    TypeContext* types;              ///< Type context for type creation
    Arena* arena;                    ///< Memory arena for allocations
    
    // Module context for visibility checking
    const char* current_module_path; ///< Current module path (e.g., "crate::foo::bar")
    const char* crate_name;          ///< Current crate/package name
    
    // Error tracking
    ResolveError* errors;            ///< First error in list
    ResolveError* errors_tail;       ///< Last error in list
    size_t error_count;              ///< Total error count
    size_t warning_count;            ///< Warning count
    
    // Statistics
    size_t variables_resolved;       ///< Number of variables resolved
    size_t functions_resolved;       ///< Number of functions resolved
    size_t types_resolved;           ///< Number of types resolved
    size_t total_lookups;            ///< Total resolution attempts
    
    // Options
    bool strict_shadowing;           ///< Warn on all shadowing
    bool require_declarations;       ///< Require explicit declarations
    bool allow_forward_refs;         ///< Allow forward references
};

// ============================================================================
// Resolver Initialization
// ============================================================================

/**
 * @brief Initialize a resolver
 * @param resolver Resolver to initialize
 * @param symbols Symbol table for lookups
 * @param types Type context for type creation
 * @param arena Memory arena
 * @return true on success
 */
bool resolver_init(Resolver* resolver, SymbolTable* symbols,
                   TypeContext* types, Arena* arena);

/**
 * @brief Destroy a resolver
 * @param resolver Resolver to destroy
 */
void resolver_destroy(Resolver* resolver);

/**
 * @brief Reset resolver state for reuse
 * @param resolver Resolver to reset
 */
void resolver_reset(Resolver* resolver);

// ============================================================================
// Name Resolution
// ============================================================================

/**
 * @brief Resolve a variable name
 * @param resolver The resolver
 * @param name Variable name to resolve
 * @return Resolution result
 */
ResolveResult resolver_resolve_variable(Resolver* resolver, const char* name);

/**
 * @brief Resolve a function name
 * @param resolver The resolver
 * @param name Function name to resolve
 * @return Resolution result
 */
ResolveResult resolver_resolve_function(Resolver* resolver, const char* name);

/**
 * @brief Resolve a type name to its Type
 * @param resolver The resolver
 * @param name Type name to resolve
 * @param name_length Length of name
 * @return Resolution result with type field set
 */
ResolveResult resolver_resolve_type(Resolver* resolver, const char* name, size_t name_length);

/**
 * @brief Resolve any identifier
 * @param resolver The resolver
 * @param name Identifier to resolve
 * @return Resolution result
 */
ResolveResult resolver_resolve_identifier(Resolver* resolver, const char* name);

/**
 * @brief Resolve a qualified name (e.g., module.function)
 * @param resolver The resolver
 * @param parts Array of name parts
 * @param part_count Number of parts
 * @return Resolution result
 */
ResolveResult resolver_resolve_qualified(Resolver* resolver, 
                                          const char** parts, 
                                          size_t part_count);

// ============================================================================
// AST Resolution
// ============================================================================

/**
 * @brief Resolve all names in an expression
 * @param resolver The resolver
 * @param expr Expression to resolve
 * @return true if all names resolved
 */
bool resolver_resolve_expr(Resolver* resolver, ASTExpr* expr);

/**
 * @brief Resolve all names in a statement
 * @param resolver The resolver
 * @param stmt Statement to resolve
 * @return true if all names resolved
 */
bool resolver_resolve_stmt(Resolver* resolver, ASTStmt* stmt);

/**
 * @brief Resolve all names in a declaration
 * @param resolver The resolver
 * @param decl Declaration to resolve
 * @return true if all names resolved
 */
bool resolver_resolve_decl(Resolver* resolver, ASTDecl* decl);

/**
 * @brief Resolve all names in a program
 * @param resolver The resolver
 * @param program Program to resolve
 * @return true if all names resolved
 */
bool resolver_resolve_program(Resolver* resolver, ASTProgram* program);

// ============================================================================
// Declaration Registration
// ============================================================================

/**
 * @brief Register a variable declaration
 * @param resolver The resolver
 * @param name Variable name
 * @param type Variable type (can be NULL for inference)
 * @param is_mutable Whether the variable is mutable
 * @param line Source line
 * @param column Source column
 * @return Registered symbol or NULL on error
 */
struct Symbol* resolver_register_variable(Resolver* resolver, 
                                          const char* name,
                                          struct Type* type,
                                          bool is_mutable,
                                          uint32_t line,
                                          uint32_t column);

/**
 * @brief Register a function declaration
 * @param resolver The resolver
 * @param name Function name
 * @param type Function type
 * @param line Source line
 * @param column Source column
 * @return Registered symbol or NULL on error
 */
struct Symbol* resolver_register_function(Resolver* resolver,
                                          const char* name,
                                          struct Type* type,
                                          uint32_t line,
                                          uint32_t column);

/**
 * @brief Register a type declaration
 * @param resolver The resolver
 * @param name Type name
 * @param type The type
 * @param line Source line
 * @param column Source column
 * @return Registered symbol or NULL on error
 */
struct Symbol* resolver_register_type(Resolver* resolver,
                                      const char* name,
                                      struct Type* type,
                                      uint32_t line,
                                      uint32_t column);

// ============================================================================
// Scope Management
// ============================================================================

/**
 * @brief Enter a new scope
 * @param resolver The resolver
 * @param type Type of scope
 * @param name Optional scope name
 * @return The new scope
 */
struct Scope* resolver_enter_scope(Resolver* resolver, int type, const char* name);

/**
 * @brief Exit the current scope
 * @param resolver The resolver
 */
void resolver_exit_scope(Resolver* resolver);

/**
 * @brief Get current scope
 * @param resolver The resolver
 * @return Current scope
 */
struct Scope* resolver_current_scope(const Resolver* resolver);

// ============================================================================
// Visibility Checking
// ============================================================================

/**
 * @brief Check if a symbol is accessible from the current context
 * @param resolver The resolver (contains current_module_path and crate_name)
 * @param symbol The symbol to check
 * @return true if symbol is accessible, false otherwise
 */
bool resolver_check_visibility(const Resolver* resolver, const Symbol* symbol);

/**
 * @brief Set the current module path for visibility checking
 * @param resolver The resolver
 * @param module_path Full module path (e.g., "crate::foo::bar")
 */
void resolver_set_current_module(Resolver* resolver, const char* module_path);

/**
 * @brief Set the crate name for visibility checking
 * @param resolver The resolver
 * @param crate_name The crate/package name
 */
void resolver_set_crate_name(Resolver* resolver, const char* crate_name);

// ============================================================================
// Error Handling
// ============================================================================

/**
 * @brief Check if resolver has errors
 * @param resolver The resolver
 * @return true if there are errors
 */
bool resolver_has_errors(const Resolver* resolver);

/**
 * @brief Check if resolver has warnings
 * @param resolver The resolver
 * @return true if there are warnings
 */
bool resolver_has_warnings(const Resolver* resolver);

/**
 * @brief Get error count
 * @param resolver The resolver
 * @return Number of errors
 */
size_t resolver_error_count(const Resolver* resolver);

/**
 * @brief Get warning count
 * @param resolver The resolver
 * @return Number of warnings
 */
size_t resolver_warning_count(const Resolver* resolver);

/**
 * @brief Get first error
 * @param resolver The resolver
 * @return First error or NULL
 */
const ResolveError* resolver_first_error(const Resolver* resolver);

/**
 * @brief Print all resolution errors
 * @param resolver The resolver
 */
void resolver_print_errors(const Resolver* resolver);

/**
 * @brief Add a resolution error
 * @param resolver The resolver
 * @param code Error code
 * @param severity Severity level
 * @param name Name that failed to resolve
 * @param message Error message
 * @param line Line number
 * @param column Column number
 */
void resolver_add_error(Resolver* resolver, 
                        ResolveErrorCode code,
                        ResolveErrorSeverity severity,
                        const char* name,
                        const char* message,
                        uint32_t line,
                        uint32_t column);

// ============================================================================
// Statistics
// ============================================================================

/**
 * @brief Print resolver statistics
 * @param resolver The resolver
 */
void resolver_print_stats(const Resolver* resolver);

/**
 * @brief Reset resolver statistics
 * @param resolver The resolver
 */
void resolver_reset_stats(Resolver* resolver);

// ============================================================================
// Utility Functions
// ============================================================================

/**
 * @brief Get error code name as string
 * @param code Error code
 * @return String representation
 */
const char* resolve_error_name(ResolveErrorCode code);

/**
 * @brief Get severity name as string
 * @param severity Severity level
 * @return String representation
 */
const char* resolve_severity_name(ResolveErrorSeverity severity);

#endif // VJ_RESOLVER_H

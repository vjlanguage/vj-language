/**
 * @file semantic_error.h
 * @brief Semantic Error Recovery System for vjlanguage
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 * 
 * This header provides comprehensive semantic error handling with:
 * - Multiple error severity levels (error, warning, info, hint)
 * - Fix suggestions for common errors
 * - Error recovery modes to continue after errors
 * - Error limiting to prevent error cascades
 * - Detailed error messages with context
 */

#ifndef VJ_SEMANTIC_ERROR_HPP
#define VJ_SEMANTIC_ERROR_HPP

#include "token.hpp"
#include "vj/type.hpp"
#include "vj/arena.hpp"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// ============================================================================
// Error Severity Levels
// ============================================================================

/**
 * @brief Semantic error severity levels
 */
enum SemanticSeverity {
    SEMANTIC_SEVERITY_HINT,      // Informational hint (suggestions)
    SEMANTIC_SEVERITY_INFO,      // Informational message
    SEMANTIC_SEVERITY_WARNING,   // Warning (code will compile)
    SEMANTIC_SEVERITY_ERROR,     // Error (code won't compile)
    SEMANTIC_SEVERITY_FATAL,     // Fatal error (stop immediately)
};

// ============================================================================
// Error Categories
// ============================================================================

/**
 * @brief Categories of semantic errors
 */
enum SemanticErrorCategory {
    SEMANTIC_CAT_TYPE,           // Type-related errors
    SEMANTIC_CAT_NAME,           // Name resolution errors
    SEMANTIC_CAT_SCOPE,          // Scope-related errors
    SEMANTIC_CAT_CONTROL_FLOW,   // Control flow errors
    SEMANTIC_CAT_DECLARATION,    // Declaration errors
    SEMANTIC_CAT_USAGE,          // Usage/reference errors
    SEMANTIC_CAT_STYLE,          // Style warnings (lint-like)
};

// ============================================================================
// Error Codes
// ============================================================================

/**
 * @brief Detailed semantic error codes
 */
enum SemanticErrorCode {
    // Type errors (1000-1099)
    SEM_ERR_TYPE_MISMATCH = 1000,
    SEM_ERR_TYPE_CANNOT_INFER,
    SEM_ERR_TYPE_NOT_CALLABLE,
    SEM_ERR_TYPE_NOT_INDEXABLE,
    SEM_ERR_TYPE_NOT_ITERABLE,
    SEM_ERR_TYPE_INVALID_BINARY_OP,
    SEM_ERR_TYPE_INVALID_UNARY_OP,
    SEM_ERR_TYPE_INVALID_CAST,
    SEM_ERR_TYPE_INCOMPATIBLE_RETURN,
    SEM_ERR_TYPE_INCOMPATIBLE_ASSIGN,
    SEM_ERR_TYPE_NO_COMMON_TYPE,
    SEM_ERR_TYPE_NULL_DEREF,
    SEM_ERR_TYPE_UNION_NOT_EXHAUSTIVE,
    
    // Name errors (1100-1199)
    SEM_ERR_NAME_UNDEFINED = 1100,
    SEM_ERR_NAME_REDEFINITION,
    SEM_ERR_NAME_SHADOWING,
    SEM_ERR_NAME_AMBIGUOUS,
    SEM_ERR_NAME_NOT_EXPORTED,
    SEM_ERR_NAME_CIRCULAR_REF,
    
    // Scope errors (1200-1299)
    SEM_ERR_SCOPE_BREAK_OUTSIDE = 1200,
    SEM_ERR_SCOPE_CONTINUE_OUTSIDE,
    SEM_ERR_SCOPE_RETURN_OUTSIDE,
    SEM_ERR_SCOPE_INVALID_ACCESS,
    
    // Declaration errors (1300-1399)
    SEM_ERR_DECL_MISSING_TYPE = 1300,
    SEM_ERR_DECL_MISSING_INIT,
    SEM_ERR_DECL_CONST_NO_INIT,
    SEM_ERR_DECL_DUPLICATE_PARAM,
    SEM_ERR_DECL_INVALID_DEFAULT,
    
    // Function errors (1400-1499)
    SEM_ERR_FUNC_MISSING_RETURN = 1400,
    SEM_ERR_FUNC_UNREACHABLE_CODE,
    SEM_ERR_FUNC_WRONG_ARGC,
    SEM_ERR_FUNC_WRONG_ARG_TYPE,
    SEM_ERR_FUNC_RECURSIVE_NO_BASE,
    
    // Usage warnings (1500-1599)
    SEM_WARN_UNUSED_VAR = 1500,
    SEM_WARN_UNUSED_PARAM,
    SEM_WARN_UNUSED_FUNC,
    SEM_WARN_DEAD_CODE,
    SEM_WARN_IMPLICIT_CONVERSION,
    SEM_WARN_SHADOWED_VAR,
    SEM_WARN_POSSIBLE_NULL,
    SEM_WARN_INFINITE_LOOP_TRUE,     // while(true)/for(;;) without break/return
    SEM_WARN_INFINITE_LOOP_COND,     // Loop with unmodified condition variable
    
    // Style hints (1600-1699)
    SEM_HINT_PREFER_CONST = 1600,
    SEM_HINT_SIMPLIFY_EXPR,
    SEM_HINT_EXPLICIT_TYPE,
    SEM_HINT_USE_PATTERN_MATCH,
};

// ============================================================================
// Fix Suggestion
// ============================================================================

/**
 * @brief Types of fix suggestions
 */
enum FixSuggestionType {
    FIX_NONE,                    // No fix available
    FIX_REPLACE,                 // Replace text
    FIX_INSERT,                  // Insert text
    FIX_DELETE,                  // Delete text
    FIX_RENAME,                  // Rename identifier
    FIX_ADD_TYPE,                // Add type annotation
    FIX_CAST,                    // Add type cast
    FIX_ADD_IMPORT,              // Add import statement
    FIX_REMOVE_UNUSED,           // Remove unused code
    FIX_ADD_RETURN,              // Add return statement
    FIX_ADD_NULL_CHECK,          // Add null check
    FIX_CHANGE_MUTABILITY,       // Change let to mut or vice versa
};

/**
 * @brief A suggested fix for an error
 */
struct FixSuggestion {
    FixSuggestionType type;      // Type of fix
    const char* description;     // Human-readable description
    Location start;              // Start of fix location
    Location end;                // End of fix location
    const char* replacement;     // Replacement text (for REPLACE, INSERT)
    const char* new_name;        // New name (for RENAME)
};

// ============================================================================
// Related Information
// ============================================================================

/**
 * @brief Related location for an error (e.g., previous definition)
 */
struct RelatedInfo {
    Location location;           // Related location
    const char* message;         // Description of relation
};

// ============================================================================
// Semantic Error
// ============================================================================

/**
 * @brief Maximum related info entries per error
 */
#define MAX_RELATED_INFO 4

/**
 * @brief Maximum fix suggestions per error
 */
#define MAX_FIX_SUGGESTIONS 4

/**
 * @brief A semantic error with full context
 */
struct SemanticError {
    // Core error info
    SemanticSeverity severity;
    SemanticErrorCode code;
    SemanticErrorCategory category;
    Location location;
    const char* message;
    
    // Type context (for type errors)
    const Type* expected_type;
    const Type* actual_type;
    
    // Name context (for name errors)
    const char* identifier;
    size_t identifier_len;
    
    // Related information
    RelatedInfo related[MAX_RELATED_INFO];
    size_t related_count;
    
    // Fix suggestions
    FixSuggestion fixes[MAX_FIX_SUGGESTIONS];
    size_t fix_count;
    
    // Source context
    const char* source_line;     // The source line (if available)
};

// ============================================================================
// Error Collector
// ============================================================================

/**
 * @brief Recovery mode for semantic analysis
 */
enum RecoveryMode {
    RECOVERY_NONE,               // Stop at first error
    RECOVERY_STATEMENT,          // Continue after statement errors
    RECOVERY_DECLARATION,        // Continue after declaration errors
    RECOVERY_FULL,               // Continue as much as possible
};

/**
 * @brief Error collector for gathering multiple errors
 */
struct SemanticErrorCollector {
    Arena* arena;                // Memory arena
    
    // Error storage
    SemanticError* errors;
    size_t error_count;
    size_t error_capacity;
    
    // Limits
    size_t max_errors;           // Maximum errors before stopping
    size_t max_warnings;         // Maximum warnings to report
    
    // Statistics by severity
    size_t fatal_count;
    size_t error_count_by_severity;
    size_t warning_count;
    size_t info_count;
    size_t hint_count;
    
    // Statistics by category
    size_t type_errors;
    size_t name_errors;
    size_t scope_errors;
    size_t decl_errors;
    size_t usage_warnings;
    
    // Recovery mode
    RecoveryMode recovery_mode;
    
    // State
    bool limit_reached;          // Max errors reached
    bool has_fatal;              // Fatal error occurred
    
    // Source context (for error messages)
    const char* source_file;
    const char* source_code;
};

// ============================================================================
// Error Collector API
// ============================================================================

/**
 * @brief Initialize an error collector
 * @param collector The collector to initialize
 * @param arena Memory arena for allocations
 * @return true on success
 */
bool semantic_error_collector_init(SemanticErrorCollector* collector, Arena* arena);

/**
 * @brief Destroy an error collector
 * @param collector The collector to destroy
 */
void semantic_error_collector_destroy(SemanticErrorCollector* collector);

/**
 * @brief Reset an error collector for reuse
 * @param collector The collector to reset
 */
void semantic_error_collector_reset(SemanticErrorCollector* collector);

/**
 * @brief Set source context for error messages
 * @param collector The collector
 * @param file Source file name
 * @param source Source code content
 */
void semantic_error_set_source(SemanticErrorCollector* collector,
                               const char* file, const char* source);

/**
 * @brief Set error limits
 * @param collector The collector
 * @param max_errors Maximum errors (0 for unlimited)
 * @param max_warnings Maximum warnings (0 for unlimited)
 */
void semantic_error_set_limits(SemanticErrorCollector* collector,
                               size_t max_errors, size_t max_warnings);

/**
 * @brief Set recovery mode
 * @param collector The collector
 * @param mode Recovery mode
 */
void semantic_error_set_recovery(SemanticErrorCollector* collector, RecoveryMode mode);

// ============================================================================
// Error Reporting API
// ============================================================================

/**
 * @brief Add a semantic error
 * @param collector The collector
 * @param severity Error severity
 * @param code Error code
 * @param location Source location
 * @param message Error message
 * @return Pointer to the error for adding related info/fixes
 */
SemanticError* semantic_error_add(SemanticErrorCollector* collector,
                                   SemanticSeverity severity,
                                   SemanticErrorCode code,
                                   Location location,
                                   const char* message);

/**
 * @brief Add a type error with expected/actual types
 * @param collector The collector
 * @param code Error code
 * @param location Source location
 * @param message Error message
 * @param expected Expected type
 * @param actual Actual type
 * @return Pointer to the error
 */
SemanticError* semantic_error_add_type(SemanticErrorCollector* collector,
                                        SemanticErrorCode code,
                                        Location location,
                                        const char* message,
                                        const Type* expected,
                                        const Type* actual);

/**
 * @brief Add a name error
 * @param collector The collector
 * @param code Error code
 * @param location Source location
 * @param message Error message
 * @param name The identifier
 * @param name_len Identifier length
 * @return Pointer to the error
 */
SemanticError* semantic_error_add_name(SemanticErrorCollector* collector,
                                        SemanticErrorCode code,
                                        Location location,
                                        const char* message,
                                        const char* name,
                                        size_t name_len);

/**
 * @brief Add related information to an error
 * @param error The error
 * @param location Related location
 * @param message Description of relation
 */
void semantic_error_add_related(SemanticError* error,
                                 Location location,
                                 const char* message);

/**
 * @brief Add a fix suggestion to an error
 * @param error The error
 * @param type Fix type
 * @param description Human-readable description
 * @param start Fix start location
 * @param end Fix end location
 * @param replacement Replacement text (can be NULL)
 */
void semantic_error_add_fix(SemanticError* error,
                            FixSuggestionType type,
                            const char* description,
                            Location start,
                            Location end,
                            const char* replacement);

// ============================================================================
// Error Query API
// ============================================================================

/**
 * @brief Check if should continue after errors
 * @param collector The collector
 * @return true if should continue
 */
bool semantic_error_should_continue(const SemanticErrorCollector* collector);

/**
 * @brief Check if there are any errors
 * @param collector The collector
 * @return true if has errors
 */
bool semantic_error_has_errors(const SemanticErrorCollector* collector);

/**
 * @brief Check if there are any warnings
 * @param collector The collector
 * @return true if has warnings
 */
bool semantic_error_has_warnings(const SemanticErrorCollector* collector);

/**
 * @brief Get total error count
 * @param collector The collector
 * @return Number of errors
 */
size_t semantic_error_count(const SemanticErrorCollector* collector);

/**
 * @brief Get an error by index
 * @param collector The collector
 * @param index Error index
 * @return Pointer to error or NULL
 */
const SemanticError* semantic_error_get(const SemanticErrorCollector* collector, size_t index);

// ============================================================================
// Error Display API
// ============================================================================

/**
 * @brief Print all errors to stderr
 * @param collector The collector
 */
void semantic_error_print_all(const SemanticErrorCollector* collector);

/**
 * @brief Print a single error to stderr
 * @param error The error
 * @param file Source file name
 * @param source Source code (for context)
 */
void semantic_error_print(const SemanticError* error,
                          const char* file,
                          const char* source);

/**
 * @brief Format an error to a buffer
 * @param error The error
 * @param buffer Output buffer
 * @param size Buffer size
 * @param file Source file name
 * @param source Source code
 * @return Number of characters written
 */
size_t semantic_error_format(const SemanticError* error,
                              char* buffer,
                              size_t size,
                              const char* file,
                              const char* source);

// ============================================================================
// Error Message Helpers
// ============================================================================

/**
 * @brief Get severity name as string
 * @param severity Severity level
 * @return String name
 */
const char* semantic_severity_name(SemanticSeverity severity);

/**
 * @brief Get error code name as string
 * @param code Error code
 * @return String name
 */
const char* semantic_error_code_name(SemanticErrorCode code);

/**
 * @brief Get category name as string
 * @param category Error category
 * @return String name
 */
const char* semantic_category_name(SemanticErrorCategory category);

/**
 * @brief Get fix type name as string
 * @param type Fix type
 * @return String name
 */
const char* semantic_fix_type_name(FixSuggestionType type);

// ============================================================================
// Error Suggestion Generators
// ============================================================================

/**
 * @brief Generate fix suggestion for undefined variable
 * @param collector Error collector
 * @param error Error to add fix to
 * @param name Undefined variable name
 * @param name_len Name length
 * @param similar_names Array of similar names found in scope
 * @param similar_count Number of similar names
 */
void semantic_suggest_similar_name(SemanticErrorCollector* collector,
                                    SemanticError* error,
                                    const char* name,
                                    size_t name_len,
                                    const char** similar_names,
                                    size_t similar_count);

/**
 * @brief Generate fix suggestion for type mismatch
 * @param collector Error collector
 * @param error Error to add fix to
 * @param expected Expected type
 * @param actual Actual type
 * @param location Expression location
 */
void semantic_suggest_type_fix(SemanticErrorCollector* collector,
                                SemanticError* error,
                                const Type* expected,
                                const Type* actual,
                                Location location);

/**
 * @brief Generate fix suggestion for missing return
 * @param collector Error collector
 * @param error Error to add fix to
 * @param return_type Expected return type
 * @param func_end Function end location
 */
void semantic_suggest_add_return(SemanticErrorCollector* collector,
                                  SemanticError* error,
                                  const Type* return_type,
                                  Location func_end);

#endif // VJ_SEMANTIC_ERROR_H

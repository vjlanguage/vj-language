/**
 * @file type_guard.h
 * @brief Type Guard System for vjlanguage
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 * 
 * Type guards are internal groundwork for narrowing within conditional
 * branches. The active VJ surface currently exposes null and truthiness
 * narrowing; runtime type-introspection and named type checks remain
 * reserved syntax until their lexer/parser/semantic/runtime contract is
 * implemented end to end.
 * 
 * Implemented or reserved type-guard patterns:
 * 
 * 1. typeof checks (reserved, not active VJ syntax):
 *    if (typeof x == "int") { ... }  // future narrowing design
 * 
 * 2. is checks (internal groundwork only):
 *    if (x is Point) { ... }         // future narrowing design
 * 
 * 3. Null checks (active):
 *    if (x != null) { ... }          // x is narrowed to non-nullable
 * 
 * 4. Truthiness checks (active):
 *    if (x) { ... }                  // x is narrowed to truthy type
 * 
 * 5. Union narrowing (future composition of an active guard):
 *    let x: int | string = ...
 *    if (typeof x == "int") { ... }  // x is narrowed to int
 * 
 * Example:
 * ```
 * let value: int | string | null = getValue()
 * 
 * if (value != null) {
 *     // value is int | string here
 *     if (typeof value == "int") { // reserved syntax today
 *         // value is int here
 *         print(value + 1)
 *     } else {
 *         // value is string here
 *         print(value.length)
 *     }
 * }
 * ```
 */

#ifndef VJ_TYPE_GUARD_HPP
#define VJ_TYPE_GUARD_HPP

#include "vj/type.hpp"
#include "ast.hpp"
#include "vj/arena.hpp"
#include "token.hpp"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// ============================================================================
// Type Guard Kinds
// ============================================================================

/**
 * @brief Types of type guard conditions
 */
enum TypeGuardKind {
    GUARD_NONE,             // No type guard detected
    GUARD_TYPEOF,           // typeof x == "type"
    GUARD_IS,               // x is Type
    GUARD_NULL_CHECK,       // x != null / x == null
    GUARD_TRUTHINESS,       // if (x) - truthy check
    GUARD_INSTANCEOF,       // x instanceof Type
    GUARD_PROPERTY,         // "property" in x
    GUARD_COMPARISON,       // x == value (for discriminated unions)
    GUARD_USER_DEFINED,     // User-defined type guard function
};

/**
 * @brief Direction of the type guard (positive or negative)
 * 
 * Positive: the condition being true narrows the type
 * Negative: the condition being false narrows the type (else branch)
 */
enum TypeGuardDirection {
    GUARD_POSITIVE,         // Type is narrowed when condition is true
    GUARD_NEGATIVE,         // Type is narrowed when condition is false
};

// ============================================================================
// Type Guard
// ============================================================================

/**
 * @brief Represents a type guard extracted from a condition
 */
struct TypeGuard {
    TypeGuardKind kind;         // What kind of guard
    TypeGuardDirection dir;     // Positive or negative narrowing
    
    // The variable being guarded
    const char* var_name;       // Variable name
    size_t var_name_len;        // Name length
    
    // Type information
    Type* narrowed_type;        // Type to narrow to (when guard is satisfied)
    Type* original_type;        // Original type before narrowing
    Type* else_type;            // Type in else branch (for union exclusion)
    
    // Source location for error reporting
    Location location;
    
    // For complex guards (AND/OR combinations)
    struct TypeGuard* left;     // Left operand (for composite guards)
    struct TypeGuard* right;    // Right operand (for composite guards)
    bool is_and;                // true for AND, false for OR
    
    // For user-defined type guards
    const char* predicate_name; // Name of type guard function

    // For GUARD_COMPARISON: `subject.field == <int>` discriminant narrowing.
    // `comparison_value` selects the zero-based union variant index when every
    // variant exposes a common `field_name` of type int.
    const char* field_name;
    size_t field_name_len;
    int64_t comparison_value;
};

/**
 * @brief Type narrowing entry in scope
 * 
 * Tracks how a variable's type is narrowed within a scope.
 */
struct TypeNarrowing {
    const char* var_name;           // Variable name
    size_t var_name_len;            // Name length
    Type* narrowed_type;            // Current narrowed type
    Type* original_type;            // Type before narrowing
    uint32_t scope_depth;           // Scope depth where narrowing applies
    struct TypeNarrowing* next;     // Next entry in chain
};

/**
 * @brief Type guard context for tracking narrowed types
 */
struct TypeGuardContext {
    Arena* arena;                   // Arena for allocations
    TypeContext* types;             // Type context for type operations
    
    // Stack of type narrowings (per scope)
    TypeNarrowing* narrowings;      // Active narrowings
    uint32_t current_depth;         // Current scope depth
    
    // Statistics
    size_t guards_extracted;        // Number of guards found
    size_t narrowings_applied;      // Number of narrowings applied
};

// ============================================================================
// Type Guard Context Management
// ============================================================================

/**
 * @brief Initialize a type guard context
 * @param ctx Context to initialize
 * @param arena Arena for allocations
 * @param types Type context
 * @return true on success
 */
bool type_guard_context_init(TypeGuardContext* ctx, Arena* arena, TypeContext* types);

/**
 * @brief Destroy a type guard context
 * @param ctx Context to destroy
 */
void type_guard_context_destroy(TypeGuardContext* ctx);

/**
 * @brief Enter a new scope for type guards
 * @param ctx The context
 */
void type_guard_enter_scope(TypeGuardContext* ctx);

/**
 * @brief Exit current scope, removing scope-specific narrowings
 * @param ctx The context
 */
void type_guard_exit_scope(TypeGuardContext* ctx);

// ============================================================================
// Type Guard Extraction
// ============================================================================

/**
 * @brief Extract type guard from a condition expression
 * 
 * Analyzes the condition and extracts any type guard patterns.
 * 
 * @param ctx Type guard context
 * @param condition The condition expression
 * @param arena Arena for allocations
 * @return Extracted type guard or NULL if no guard found
 */
TypeGuard* type_guard_extract(TypeGuardContext* ctx, ASTExpr* condition, Arena* arena);

bool type_guard_build_expression_path(Arena* arena, const ASTExpr* expr,
                                      const char** out_path, size_t* out_path_len);

/**
 * @brief Check if an expression is a typeof check
 * @param expr The expression to check
 * @param out_var_name Output: variable name (if found)
 * @param out_type_name Output: type name being checked
 * @return true if this is a typeof check
 */
bool type_guard_is_typeof_check(ASTExpr* expr, 
                                  const char** out_var_name,
                                  const char** out_type_name);

/**
 * @brief Check if an expression is a null check
 * @param expr The expression to check
 * @param out_var_name Output: variable name (if found)
 * @param out_is_not_null Output: true if checking != null
 * @return true if this is a null check
 */
bool type_guard_is_null_check(ASTExpr* expr,
                                const char** out_var_name,
                                bool* out_is_not_null);

/**
 * @brief Check if an internal AST represents a future named type check
 * @param expr The expression to check
 * @param out_var_name Output: variable name
 * @param out_type_name Output: type being checked
 * @return true if this is the legacy internal representation
 */
bool type_guard_is_is_check(ASTExpr* expr,
                              const char** out_var_name,
                              const char** out_type_name);

// ============================================================================
// Type Narrowing Operations
// ============================================================================

/**
 * @brief Apply a type guard's narrowing to the context
 * 
 * After entering a guarded block, call this to apply the narrowing.
 * 
 * @param ctx Type guard context
 * @param guard The type guard to apply
 */
void type_guard_apply(TypeGuardContext* ctx, TypeGuard* guard);

/**
 * @brief Apply the negation of a type guard (for else branches)
 * @param ctx Type guard context
 * @param guard The type guard whose negation to apply
 */
void type_guard_apply_negation(TypeGuardContext* ctx, TypeGuard* guard);

/**
 * @brief Look up the narrowed type for a variable
 * @param ctx Type guard context
 * @param var_name Variable name
 * @param var_name_len Name length
 * @return Narrowed type, or NULL if not narrowed
 */
Type* type_guard_lookup_narrowed(TypeGuardContext* ctx,
                                   const char* var_name,
                                   size_t var_name_len);

/**
 * @brief Remove narrowing for a variable
 * @param ctx Type guard context
 * @param var_name Variable name
 * @param var_name_len Name length
 */
void type_guard_remove_narrowing(TypeGuardContext* ctx,
                                   const char* var_name,
                                   size_t var_name_len);

// ============================================================================
// Type Operations for Guards
// ============================================================================

/**
 * @brief Narrow a union type by excluding a variant
 * 
 * Given a union type A | B | C and excluding B, returns A | C.
 * 
 * @param ctx Type context
 * @param union_type The union type to narrow
 * @param excluded The type to exclude
 * @param arena Arena for allocations
 * @return Narrowed union type (or single type if only one remains)
 */
Type* type_narrow_exclude(TypeContext* ctx, Type* union_type, 
                           Type* excluded, Arena* arena);

/**
 * @brief Narrow a union type by including only a specific variant
 * 
 * Given a union type A | B | C and including B, returns B.
 * 
 * @param union_type The union type to narrow
 * @param included The type to select
 * @return The included type if found in union, NULL otherwise
 */
Type* type_narrow_include(Type* union_type, Type* included);

/**
 * @brief Remove null from a nullable type
 * @param ctx Type context
 * @param type The nullable type
 * @param arena Arena for allocations
 * @return Non-nullable version of the type
 */
Type* type_remove_null(TypeContext* ctx, Type* type, Arena* arena);

/**
 * @brief Check if a type is narrowable (union or nullable)
 * @param type The type to check
 * @return true if the type can be narrowed
 */
bool type_is_narrowable(Type* type);

/**
 * @brief Get the type name string from a typeof result
 * @param type The type
 * @return String representation for typeof (e.g., "int", "string")
 */
const char* type_get_typeof_name(Type* type);

/**
 * @brief Parse a typeof string to a type
 * @param ctx Type context
 * @param type_name The type name string
 * @return Corresponding type, or NULL if unknown
 */
Type* type_from_typeof_name(TypeContext* ctx, const char* type_name);

// ============================================================================
// Utility Functions
// ============================================================================

/**
 * @brief Get a human-readable name for a guard kind
 * @param kind The guard kind
 * @return String name
 */
const char* type_guard_kind_name(TypeGuardKind kind);

/**
 * @brief Print type guard for debugging
 * @param guard The guard to print
 */
void type_guard_print(TypeGuard* guard);

/**
 * @brief Print all active narrowings for debugging
 * @param ctx The context
 */
void type_guard_print_narrowings(TypeGuardContext* ctx);

#endif // VJ_TYPE_GUARD_H

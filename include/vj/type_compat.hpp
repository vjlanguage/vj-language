/**
 * @file type_compat.h
 * @brief Type Compatibility Checking for vjlanguage
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 * 
 * This header provides comprehensive type compatibility checking functionality.
 * It determines whether one type can be used in place of another in various
 * contexts (assignment, function calls, returns, etc.).
 * 
 * Key concepts:
 * - Assignability: Can a value of type A be assigned to a variable of type B?
 * - Castability: Can a value of type A be explicitly cast to type B?
 * - Coercion: What implicit conversions are applied?
 * - Subtyping: Is type A a subtype of type B?
 */

#ifndef VJ_TYPE_COMPAT_HPP
#define VJ_TYPE_COMPAT_HPP

#include "vj/type.hpp"
#include "vj/arena.hpp"
#include <stdbool.h>
#include <stddef.h>

// ============================================================================
// Compatibility Result Types
// ============================================================================

/**
 * @brief Type compatibility levels
 * 
 * Describes the relationship between two types in terms of compatibility.
 * Higher values indicate "better" compatibility.
 */
enum class CompatLevel : unsigned char {
    COMPAT_NONE = 0,          // Types are incompatible
    COMPAT_EXPLICIT_CAST,     // Requires explicit cast (may lose data)
    COMPAT_IMPLICIT_COERCE,   // Implicit coercion (safe widening)
    COMPAT_SUBTYPE,           // Source is subtype of target
    COMPAT_EXACT,             // Types are exactly equal
};

/**
 * @brief Coercion kind applied during type conversion
 */
enum class CoercionKind : unsigned char {
    COERCE_NONE = 0,          // No coercion needed
    COERCE_INT_TO_FLOAT,      // int -> float (widening)
    COERCE_FLOAT_TO_INT,      // float -> int (narrowing, requires cast)
    COERCE_NULL_TO_NULLABLE,  // null -> T?
    COERCE_TO_NULLABLE,       // T -> T?
    COERCE_TO_ANY,            // T -> any
    COERCE_FROM_ANY,          // any -> T (requires cast)
    COERCE_ARRAY_ELEMENT,     // [T] -> [U] where T compatible with U
    COERCE_STRUCT_WIDEN,      // Struct with extra fields to struct with fewer
    COERCE_NEVER_TO_ANY,      // never -> T (bottom type)
    COERCE_STRING_TO_BOOL,    // string -> bool (non-empty check, requires cast)
    COERCE_INT_TO_BOOL,       // int -> bool (non-zero check, requires cast)
    COERCE_BOOL_TO_INT,       // bool -> int (0 or 1)
};

/**
 * @brief Context in which compatibility is checked
 * 
 * Different contexts may have different compatibility rules.
 */
enum class CompatContext : unsigned char {
    COMPAT_CTX_ASSIGNMENT,    // Variable assignment: let x: T = value
    COMPAT_CTX_RETURN,        // Function return: return value
    COMPAT_CTX_ARGUMENT,      // Function argument: foo(value)
    COMPAT_CTX_BINARY_OP,     // Binary operation: a + b
    COMPAT_CTX_COMPARISON,    // Comparison: a < b
    COMPAT_CTX_EQUALITY,      // Equality: a == b
    COMPAT_CTX_TERNARY,       // Ternary: cond ? a : b
    COMPAT_CTX_ARRAY_ELEMENT, // Array literal: [a, b, c]
    COMPAT_CTX_CAST,          // Explicit cast: value as T
    COMPAT_CTX_INDEX,         // Array indexing: arr[i]
    COMPAT_CTX_CONDITION,     // Conditional: if (cond), while (cond)
};

/**
 * @brief Detailed compatibility result
 */
struct CompatResult {
    CompatLevel level;        // Overall compatibility level
    CoercionKind coercion;    // Coercion applied (if any)
    bool requires_cast;       // Whether explicit cast is required
    bool may_lose_data;       // Whether conversion may lose data
    bool may_fail_runtime;    // Whether conversion may fail at runtime
    const char* reason;       // Human-readable reason (if incompatible)
};

// ============================================================================
// Compatibility Checker Context
// ============================================================================

/**
 * @brief Options for compatibility checking
 */
struct CompatOptions {
    bool strict_nullability;  // Strict null checking (default: true)
    bool allow_implicit_any;  // Allow implicit coercion to any (default: false)
    bool allow_widening;      // Allow numeric widening (default: true)
    bool allow_narrowing;     // Allow numeric narrowing (requires cast, default: false)
    bool structural_typing;   // Use structural typing for structs (default: false)
};

/**
 * @brief Type compatibility checker context
 */
struct TypeCompatChecker {
    TypeContext* types;       // Type context
    Arena* arena;             // Arena for allocations
    CompatOptions options;    // Checker options
    
    // Statistics
    size_t checks_performed;
    size_t compatible_count;
    size_t incompatible_count;
    size_t coercions_applied;
};

// ============================================================================
// Initialization
// ============================================================================

/**
 * @brief Get default compatibility options
 * @return Default options
 */
CompatOptions compat_options_default(void);

/**
 * @brief Get strict compatibility options (no implicit conversions)
 * @return Strict options
 */
CompatOptions compat_options_strict(void);

/**
 * @brief Get permissive compatibility options (maximum flexibility)
 * @return Permissive options
 */
CompatOptions compat_options_permissive(void);

/**
 * @brief Initialize a type compatibility checker
 * @param checker The checker to initialize
 * @param types Type context
 * @param arena Arena for allocations
 * @return true on success
 */
bool type_compat_init(TypeCompatChecker* checker, TypeContext* types, Arena* arena);

/**
 * @brief Initialize with custom options
 * @param checker The checker to initialize
 * @param types Type context
 * @param arena Arena for allocations
 * @param options Custom options
 * @return true on success
 */
bool type_compat_init_with_options(TypeCompatChecker* checker, TypeContext* types,
                                    Arena* arena, CompatOptions options);

/**
 * @brief Destroy a type compatibility checker
 * @param checker The checker to destroy
 */
void type_compat_destroy(TypeCompatChecker* checker);

/**
 * @brief Reset compatibility checker statistics
 * @param checker The checker to reset
 */
void type_compat_reset_stats(TypeCompatChecker* checker);

// ============================================================================
// Basic Compatibility Checks
// ============================================================================

/**
 * @brief Check if source type is assignable to target type
 * @param checker The compatibility checker
 * @param target Target type (left-hand side)
 * @param source Source type (right-hand side)
 * @return Detailed compatibility result
 */
CompatResult type_compat_check(TypeCompatChecker* checker,
                                const Type* target, const Type* source);

/**
 * @brief Check compatibility in a specific context
 * @param checker The compatibility checker
 * @param target Target type
 * @param source Source type
 * @param context The context of the check
 * @return Detailed compatibility result
 */
CompatResult type_compat_check_context(TypeCompatChecker* checker,
                                        const Type* target, const Type* source,
                                        CompatContext context);

/**
 * @brief Quick check if types are compatible (ignores details)
 * @param checker The compatibility checker
 * @param target Target type
 * @param source Source type
 * @return true if assignable without explicit cast
 */
bool type_compat_assignable(TypeCompatChecker* checker,
                            const Type* target, const Type* source);

/**
 * @brief Check if explicit cast is valid
 * @param checker The compatibility checker
 * @param target Target type
 * @param source Source type
 * @return true if cast is valid
 */
bool type_compat_castable(TypeCompatChecker* checker,
                          const Type* target, const Type* source);

// ============================================================================
// Specific Type Relationship Checks
// ============================================================================

/**
 * @brief Check if types are exactly equal
 * @param a First type
 * @param b Second type
 * @return true if types are structurally identical
 */
bool type_compat_equal(const Type* a, const Type* b);

/**
 * @brief Check if source is a subtype of target
 * @param checker The compatibility checker
 * @param target Supertype
 * @param source Potential subtype
 * @return true if source is subtype of target
 */
bool type_compat_is_subtype(TypeCompatChecker* checker,
                            const Type* target, const Type* source);

/**
 * @brief Check if a struct type implements an interface
 * @param checker Type compatibility checker
 * @param struct_type The struct type to check
 * @param interface_type The interface type to check against
 * @return true if struct implements interface
 */
bool type_struct_implements_interface(TypeCompatChecker* checker,
                                       const Type* struct_type,
                                       const Type* interface_type);

/**
 * @brief Check if a type is a supertype of another
 * @param checker The compatibility checker
 * @param target Potential supertype
 * @param source Subtype
 * @return true if target is supertype of source
 */
bool type_compat_is_supertype(TypeCompatChecker* checker,
                              const Type* target, const Type* source);

// ============================================================================
// Common Type Calculation
// ============================================================================

/**
 * @brief Find the least upper bound (join) of two types
 * @param checker The compatibility checker
 * @param a First type
 * @param b Second type
 * @return Least upper bound type, or error type if none exists
 */
Type* type_compat_join(TypeCompatChecker* checker, const Type* a, const Type* b);

/**
 * @brief Find the greatest lower bound (meet) of two types
 * @param checker The compatibility checker
 * @param a First type
 * @param b Second type
 * @return Greatest lower bound type, or never type if none exists
 */
Type* type_compat_meet(TypeCompatChecker* checker, const Type* a, const Type* b);

/**
 * @brief Find common type for array of types (for array literals, ternary, etc.)
 * @param checker The compatibility checker
 * @param types Array of types
 * @param count Number of types
 * @return Common type, or error type if incompatible
 */
Type* type_compat_common(TypeCompatChecker* checker, Type** types, size_t count);

// ============================================================================
// Compound Type Compatibility
// ============================================================================

/**
 * @brief Check array type compatibility
 * @param checker The compatibility checker
 * @param target Target array type
 * @param source Source array type
 * @return Compatibility result
 */
CompatResult type_compat_check_array(TypeCompatChecker* checker,
                                      const Type* target, const Type* source);

/**
 * @brief Check function type compatibility (for callbacks, lambdas)
 * @param checker The compatibility checker
 * @param target Target function type
 * @param source Source function type
 * @return Compatibility result
 * 
 * Function compatibility uses contravariant parameters and covariant return.
 */
CompatResult type_compat_check_function(TypeCompatChecker* checker,
                                         const Type* target, const Type* source);

/**
 * @brief Check struct type compatibility
 * @param checker The compatibility checker
 * @param target Target struct type
 * @param source Source struct type
 * @return Compatibility result
 */
CompatResult type_compat_check_struct(TypeCompatChecker* checker,
                                       const Type* target, const Type* source);

// ============================================================================
// Coercion Operations
// ============================================================================

/**
 * @brief Get the coercion required between two types
 * @param checker The compatibility checker
 * @param target Target type
 * @param source Source type
 * @return Coercion kind, or COERCE_NONE if not applicable
 */
CoercionKind type_compat_get_coercion(TypeCompatChecker* checker,
                                       const Type* target, const Type* source);

/**
 * @brief Check if coercion is safe (no data loss)
 * @param coercion The coercion kind
 * @return true if coercion is safe
 */
bool type_compat_coercion_safe(CoercionKind coercion);

/**
 * @brief Check if coercion requires explicit cast
 * @param coercion The coercion kind
 * @return true if cast is required
 */
bool type_compat_coercion_requires_cast(CoercionKind coercion);

/**
 * @brief Get string name of coercion kind
 * @param coercion The coercion kind
 * @return Human-readable name
 */
const char* type_compat_coercion_name(CoercionKind coercion);

// ============================================================================
// Type Category Checks
// ============================================================================

/**
 * @brief Check if type can be used in arithmetic operations
 * @param type The type to check
 * @return true if type supports arithmetic
 */
bool type_compat_is_arithmetic(const Type* type);

/**
 * @brief Check if type can be used in comparison operations
 * @param type The type to check
 * @return true if type supports comparison
 */
bool type_compat_is_comparable(const Type* type);

/**
 * @brief Check if type can be used in equality operations
 * @param type The type to check
 * @return true if type supports equality
 */
bool type_compat_is_equatable(const Type* type);

/**
 * @brief Check if type can be used in logical operations
 * @param type The type to check
 * @return true if type supports logical ops
 */
bool type_compat_is_logical(const Type* type);

/**
 * @brief Check if type can be indexed
 * @param type The type to check
 * @return true if type supports indexing
 */
bool type_compat_is_indexable(const Type* type);

/**
 * @brief Check if type can be called as function
 * @param type The type to check
 * @return true if type is callable
 */
bool type_compat_is_callable(const Type* type);

/**
 * @brief Check if type can be iterated
 * @param type The type to check
 * @return true if type is iterable
 */
bool type_compat_is_iterable(const Type* type);

/**
 * @brief Check if type is hashable (can be used as map key)
 * @param type The type to check
 * @return true if type is hashable
 */
bool type_compat_is_hashable(const Type* type);

// ============================================================================
// Binary Operation Type Rules
// ============================================================================

/**
 * @brief Check if binary operation is valid for given types
 * @param checker The compatibility checker
 * @param op Token type of operator
 * @param left Left operand type
 * @param right Right operand type
 * @param result_out Output: result type (may be NULL)
 * @return Compatibility result
 */
CompatResult type_compat_check_binary_op(TypeCompatChecker* checker,
                                          int op,  // VJTokenType
                                          const Type* left,
                                          const Type* right,
                                          Type** result_out);

/**
 * @brief Check if unary operation is valid for given type
 * @param checker The compatibility checker
 * @param op Token type of operator
 * @param operand Operand type
 * @param result_out Output: result type (may be NULL)
 * @return Compatibility result
 */
CompatResult type_compat_check_unary_op(TypeCompatChecker* checker,
                                         int op,  // VJTokenType
                                         const Type* operand,
                                         Type** result_out);

// ============================================================================
// Utility Functions
// ============================================================================

/**
 * @brief Get string name of compatibility level
 * @param level The compatibility level
 * @return Human-readable name
 */
const char* type_compat_level_name(CompatLevel level);

/**
 * @brief Get string name of compatibility context
 * @param context The context
 * @return Human-readable name
 */
const char* type_compat_context_name(CompatContext context);

/**
 * @brief Print compatibility result (for debugging)
 * @param result The result to print
 */
void type_compat_print_result(const CompatResult* result);

/**
 * @brief Print checker statistics
 * @param checker The checker
 */
void type_compat_print_stats(const TypeCompatChecker* checker);

/**
 * @brief Create a "compatible" result
 * @param level Compatibility level
 * @param coercion Coercion kind
 * @return Compatibility result
 */
CompatResult type_compat_result_ok(CompatLevel level, CoercionKind coercion);

/**
 * @brief Create an "incompatible" result
 * @param reason Reason for incompatibility
 * @return Compatibility result
 */
CompatResult type_compat_result_error(const char* reason);

#endif // VJ_TYPE_COMPAT_H

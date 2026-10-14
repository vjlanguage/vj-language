/**
 * @file type_infer.h
 * @brief Type Inference Framework for vjlanguage
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 * 
 * This header provides a type inference framework based on constraint-based
 * type inference (similar to Hindley-Milner). The framework works in phases:
 * 
 * 1. Constraint Generation: Traverse AST and generate type constraints
 * 2. Constraint Solving: Unify constraints to find type solutions
 * 3. Type Application: Apply solved types back to AST nodes
 * 
 * Key concepts:
 * - Type variables (τ): Placeholders for unknown types
 * - Constraints: Equations between types (τ1 = τ2)
 * - Substitution: Mapping from type variables to types
 * - Unification: Finding substitutions that satisfy constraints
 */

#ifndef VJ_TYPE_INFER_HPP
#define VJ_TYPE_INFER_HPP

#include "vj/type.hpp"
#include "ast.hpp"
#include "vj/arena.hpp"
#include <stdbool.h>
#include <stddef.h>

// ============================================================================
// Type Constraint Kinds
// ============================================================================

/**
 * @brief Kinds of type constraints
 */
enum ConstraintKind {
    // Basic constraints
    CONSTRAINT_EQUAL,           // τ1 = τ2 (types must be equal)
    CONSTRAINT_COMPATIBLE,      // τ1 <: τ2 (τ1 assignable to τ2)
    
    // Operator constraints
    CONSTRAINT_ARITHMETIC,      // τ must be numeric (int or float)
    CONSTRAINT_COMPARABLE,      // τ must support comparison
    CONSTRAINT_INDEXABLE,       // τ must support indexing
    CONSTRAINT_CALLABLE,        // τ must be a function
    
    // Structural constraints
    CONSTRAINT_HAS_FIELD,       // τ must have a specific field
    CONSTRAINT_ELEMENT_OF,      // τ1 is element type of array τ2
    CONSTRAINT_RETURN_OF,       // τ1 is return type of function τ2
    CONSTRAINT_PARAM_OF,        // τ1 is parameter type of function τ2
    
    // Special constraints
    CONSTRAINT_INSTANCE_OF,     // τ is instance of generic type
    CONSTRAINT_DEFAULT,         // τ has default value
};

// ============================================================================
// Type Constraint
// ============================================================================

/**
 * @brief A type constraint
 */
struct TypeConstraintField {
    const char* field_name;
    size_t field_name_length;
    Type* field_type;
};

struct TypeConstraintParam {
    size_t param_index;
};

struct TypeConstraint {
    ConstraintKind kind;
    Type* left;                 // Left type (or main type for single-type constraints)
    Type* right;                // Right type (for binary constraints)
    Location location;          // Source location for error reporting
    
    // Additional data for specific constraint kinds
    union {
        TypeConstraintField field;  // For CONSTRAINT_HAS_FIELD
        TypeConstraintParam param;  // For CONSTRAINT_PARAM_OF
    } data;
    
    struct TypeConstraint* next; // Linked list for constraint set
};

// ============================================================================
// Substitution
// ============================================================================

/**
 * @brief A substitution entry (type variable -> type)
 */
struct SubstitutionEntry {
    uint32_t var_id;            // Type variable ID
    Type* type;                 // Substituted type
    struct SubstitutionEntry* next;
};

/**
 * @brief A substitution (set of type variable mappings)
 */
struct Substitution {
    SubstitutionEntry* entries;
    size_t count;
    Arena* arena;
};

// ============================================================================
// Inference Error
// ============================================================================

/**
 * @brief Type inference error codes
 */
enum InferErrorCode {
    INFER_ERROR_NONE,
    INFER_ERROR_UNIFICATION,    // Unification failed (types incompatible)
    INFER_ERROR_OCCURS_CHECK,   // Occurs check failed (infinite type)
    INFER_ERROR_UNBOUND_VAR,    // Unbound type variable
    INFER_ERROR_NOT_CALLABLE,   // Expected function type
    INFER_ERROR_NOT_INDEXABLE,  // Expected array type
    INFER_ERROR_NO_FIELD,       // Field not found
    INFER_ERROR_ARITY,          // Wrong number of arguments
    INFER_ERROR_AMBIGUOUS,      // Ambiguous type (could not infer)
};

/**
 * @brief Type inference error
 */
struct InferError {
    InferErrorCode code;
    const char* message;
    Location location;
    const Type* expected;
    const Type* actual;
    struct InferError* next;
};

// ============================================================================
// Type Inference Context
// ============================================================================

/**
 * @brief Type inference context
 */
struct TypeInferContext {
    TypeContext* types;         // Type context for creating types
    Arena* arena;               // Arena for allocations
    
    // Constraint set
    TypeConstraint* constraints;
    TypeConstraint* constraints_tail;
    size_t constraint_count;
    
    // Substitution
    Substitution substitution;
    
    // Type variable counter
    uint32_t next_var_id;
    
    // Error tracking
    InferError* errors;
    InferError* errors_tail;
    size_t error_count;
    
    // Options
    bool allow_implicit_any;    // Allow inferring 'any' for ambiguous types
    bool strict_null_checks;    // Require explicit null handling
    
    // Statistics
    size_t vars_created;
    size_t constraints_generated;
    size_t unifications_performed;
};

// ============================================================================
// Context Management
// ============================================================================

/**
 * @brief Initialize a type inference context
 * @param ctx The context to initialize
 * @param types Type context for type creation
 * @param arena Arena for allocations
 * @return true on success
 */
bool type_infer_init(TypeInferContext* ctx, TypeContext* types, Arena* arena);

/**
 * @brief Destroy a type inference context
 * @param ctx The context to destroy
 */
void type_infer_destroy(TypeInferContext* ctx);

/**
 * @brief Reset context for reuse
 * @param ctx The context to reset
 */
void type_infer_reset(TypeInferContext* ctx);

// ============================================================================
// Type Variable Creation
// ============================================================================

/**
 * @brief Create a fresh type variable
 * @param ctx Inference context
 * @return New type variable
 */
Type* type_infer_fresh_var(TypeInferContext* ctx);

/**
 * @brief Create a named type variable (for better error messages)
 * @param ctx Inference context
 * @param name Variable name
 * @return New type variable
 */
Type* type_infer_named_var(TypeInferContext* ctx, const char* name);

// ============================================================================
// Constraint Generation
// ============================================================================

/**
 * @brief Add an equality constraint (τ1 = τ2)
 * @param ctx Inference context
 * @param left First type
 * @param right Second type
 * @param location Source location
 */
void type_infer_constrain_equal(TypeInferContext* ctx, Type* left, Type* right,
                                Location location);

/**
 * @brief Add a compatibility constraint (τ1 <: τ2)
 * @param ctx Inference context
 * @param source Source type
 * @param target Target type
 * @param location Source location
 */
void type_infer_constrain_compatible(TypeInferContext* ctx, Type* source,
                                     Type* target, Location location);

/**
 * @brief Add an arithmetic constraint (τ must be numeric)
 * @param ctx Inference context
 * @param type The type that must be numeric
 * @param location Source location
 */
void type_infer_constrain_arithmetic(TypeInferContext* ctx, Type* type,
                                     Location location);

/**
 * @brief Add a callable constraint (τ must be a function)
 * @param ctx Inference context
 * @param type The type that must be callable
 * @param location Source location
 */
void type_infer_constrain_callable(TypeInferContext* ctx, Type* type,
                                   Location location);

/**
 * @brief Add an indexable constraint (τ must be an array)
 * @param ctx Inference context
 * @param type The type that must be indexable
 * @param location Source location
 */
void type_infer_constrain_indexable(TypeInferContext* ctx, Type* type,
                                    Location location);

/**
 * @brief Add a field constraint (τ must have field with type)
 * @param ctx Inference context
 * @param struct_type The struct type
 * @param field_name Field name
 * @param field_name_length Field name length
 * @param field_type Expected field type
 * @param location Source location
 */
void type_infer_constrain_field(TypeInferContext* ctx, Type* struct_type,
                                const char* field_name, size_t field_name_length,
                                Type* field_type, Location location);

/**
 * @brief Add an element-of constraint (τ1 is element of array τ2)
 * @param ctx Inference context
 * @param element_type Element type
 * @param array_type Array type
 * @param location Source location
 */
void type_infer_constrain_element_of(TypeInferContext* ctx, Type* element_type,
                                     Type* array_type, Location location);

/**
 * @brief Add a return-of constraint (τ1 is return type of function τ2)
 * @param ctx Inference context
 * @param return_type Return type
 * @param func_type Function type
 * @param location Source location
 */
void type_infer_constrain_return_of(TypeInferContext* ctx, Type* return_type,
                                    Type* func_type, Location location);

// ============================================================================
// Constraint Solving (Unification)
// ============================================================================

/**
 * @brief Solve all constraints via unification
 * @param ctx Inference context
 * @return true if all constraints solved successfully
 */
bool type_infer_solve(TypeInferContext* ctx);

/**
 * @brief Unify two types (find substitution making them equal)
 * @param ctx Inference context
 * @param a First type
 * @param b Second type
 * @param location Source location for error reporting
 * @return true if unification successful
 */
bool type_infer_unify(TypeInferContext* ctx, Type* a, Type* b, Location location);

/**
 * @brief Occurs check: does type variable occur in type?
 * @param ctx Inference context
 * @param var Type variable
 * @param type Type to check
 * @return true if var occurs in type
 */
bool type_infer_occurs_check(TypeInferContext* ctx, const Type* var, const Type* type);

// ============================================================================
// Substitution Operations
// ============================================================================

/**
 * @brief Add a binding to the substitution
 * @param ctx Inference context
 * @param var_id Type variable ID
 * @param type Type to bind
 * @return true on success
 */
bool type_infer_bind(TypeInferContext* ctx, uint32_t var_id, Type* type);

/**
 * @brief Look up a type variable in the substitution
 * @param ctx Inference context
 * @param var_id Type variable ID
 * @return Bound type, or NULL if not bound
 */
Type* type_infer_lookup(TypeInferContext* ctx, uint32_t var_id);

/**
 * @brief Apply substitution to a type
 * @param ctx Inference context
 * @param type Type to substitute
 * @return Type with all bound variables replaced
 */
Type* type_infer_apply(TypeInferContext* ctx, Type* type);

/**
 * @brief Compose two substitutions
 * @param ctx Inference context
 * @param other Additional substitution to compose
 */
void type_infer_compose(TypeInferContext* ctx, const Substitution* other);

// ============================================================================
// AST Type Inference
// ============================================================================

/**
 * @brief Infer the type of an expression
 * @param ctx Inference context
 * @param expr Expression to infer
 * @return Inferred type (may be type variable)
 */
Type* type_infer_expr(TypeInferContext* ctx, const ASTExpr* expr);

/**
 * @brief Infer types for a statement
 * @param ctx Inference context
 * @param stmt Statement to process
 * @return true on success
 */
bool type_infer_stmt(TypeInferContext* ctx, const ASTStmt* stmt);

/**
 * @brief Infer types for a program
 * @param ctx Inference context
 * @param program Program to process
 * @return true on success
 */
bool type_infer_program(TypeInferContext* ctx, const ASTProgram* program);

/**
 * @brief Infer type for variable declaration
 * @param ctx Inference context
 * @param decl Variable declaration
 * @return Inferred type
 */
Type* type_infer_var_decl(TypeInferContext* ctx, const ASTStmt* decl);

/**
 * @brief Infer type for function declaration
 * @param ctx Inference context
 * @param func Function declaration
 * @return Inferred function type
 */
Type* type_infer_func_decl(TypeInferContext* ctx, const ASTStmt* func);

// ============================================================================
// Expression-Specific Inference
// ============================================================================

/**
 * @brief Infer type of binary expression
 * @param ctx Inference context
 * @param expr Binary expression
 * @return Inferred result type
 */
Type* type_infer_binary(TypeInferContext* ctx, const ASTExpr* expr);

/**
 * @brief Infer type of function call
 * @param ctx Inference context
 * @param expr Call expression
 * @return Inferred return type
 */
Type* type_infer_call(TypeInferContext* ctx, const ASTExpr* expr);

/**
 * @brief Infer type of array index expression
 * @param ctx Inference context
 * @param expr Index expression
 * @return Inferred element type
 */
Type* type_infer_index(TypeInferContext* ctx, const ASTExpr* expr);

/**
 * @brief Infer type of member access expression
 * @param ctx Inference context
 * @param expr Member expression
 * @return Inferred field type
 */
Type* type_infer_member(TypeInferContext* ctx, const ASTExpr* expr);

/**
 * @brief Infer type of ternary expression
 * @param ctx Inference context
 * @param expr Ternary expression
 * @return Inferred common type
 */
Type* type_infer_ternary(TypeInferContext* ctx, const ASTExpr* expr);

// ============================================================================
// Error Handling
// ============================================================================

/**
 * @brief Check if inference has errors
 * @param ctx Inference context
 * @return true if errors occurred
 */
bool type_infer_has_errors(const TypeInferContext* ctx);

/**
 * @brief Get error count
 * @param ctx Inference context
 * @return Number of errors
 */
size_t type_infer_error_count(const TypeInferContext* ctx);

/**
 * @brief Get error by index
 * @param ctx Inference context
 * @param index Error index
 * @return Error, or NULL if out of bounds
 */
const InferError* type_infer_get_error(const TypeInferContext* ctx, size_t index);

/**
 * @brief Add an inference error
 * @param ctx Inference context
 * @param code Error code
 * @param message Error message
 * @param location Source location
 * @param expected Expected type (nullable)
 * @param actual Actual type (nullable)
 */
void type_infer_add_error(TypeInferContext* ctx, InferErrorCode code,
                          const char* message, Location location,
                          const Type* expected, const Type* actual);

/**
 * @brief Get error message for error code
 * @param code Error code
 * @return Human-readable error message
 */
const char* type_infer_error_message(InferErrorCode code);

// ============================================================================
// Debugging and Printing
// ============================================================================

/**
 * @brief Print all constraints (for debugging)
 * @param ctx Inference context
 */
void type_infer_print_constraints(const TypeInferContext* ctx);

/**
 * @brief Print the substitution (for debugging)
 * @param ctx Inference context
 */
void type_infer_print_substitution(const TypeInferContext* ctx);

/**
 * @brief Print all errors (for debugging)
 * @param ctx Inference context
 */
void type_infer_print_errors(const TypeInferContext* ctx);

/**
 * @brief Get constraint kind name
 * @param kind Constraint kind
 * @return String name of the constraint kind
 */
const char* constraint_kind_name(ConstraintKind kind);

// ============================================================================
// Instantiation and Generalization
// ============================================================================

/**
 * @brief Instantiate a polymorphic type (replace bound variables with fresh ones)
 * @param ctx Inference context
 * @param type Polymorphic type
 * @return Instantiated type with fresh variables
 */
Type* type_infer_instantiate(TypeInferContext* ctx, const Type* type);

/**
 * @brief Generalize a type (abstract over free type variables)
 * @param ctx Inference context
 * @param type Type to generalize
 * @return Generalized type
 */
Type* type_infer_generalize(TypeInferContext* ctx, Type* type);

#endif // VJ_TYPE_INFER_H

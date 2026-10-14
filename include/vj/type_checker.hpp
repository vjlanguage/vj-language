/**
 * @file type_checker.h
 * @brief Type Checker for vjlanguage
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 * 
 * This header provides type checking functionality for AST nodes.
 * It determines types of expressions and validates type correctness.
 * 
 * The type checker performs:
 * - Expression type inference and checking
 * - Statement validation (control flow, returns)
 * - Declaration type checking (variables, functions, structs)
 * - Symbol table integration for name resolution
 * - Function call argument validation
 * - Struct member access validation
 */

#ifndef VJ_TYPE_CHECKER_HPP
#define VJ_TYPE_CHECKER_HPP

#include "vj/semantic_declaration_catalogue.hpp"
#include "vj/type.hpp"
#include "ast.hpp"
#include "vj/symbol_table.hpp"
#include "vj/arena.hpp"
#include "vj/type_guard.hpp"
#include "vj/checked_call_fact.hpp"
#include "vj/checked_body_fact.hpp"
#include <stdbool.h>
#include <stddef.h>
#include <vector>
#include <unordered_map>
#include <unordered_set>

struct VJModuleLoader;
namespace vj { class PackageCompilationSession; }


// ============================================================================
// Type Error
// ============================================================================

/**
 * @brief Type error severity levels
 */
enum TypeErrorSeverity {
    TYPE_ERROR_NONE,
    TYPE_ERROR_WARNING,
    TYPE_ERROR_ERROR,
};

/**
 * @brief Type error codes for specific error types
 */
enum TypeErrorCode {
    TYPE_ERR_NONE = 0,
    TYPE_ERR_TYPE_MISMATCH,           // Types don't match
    TYPE_ERR_UNDEFINED_VARIABLE,      // Variable not defined
    TYPE_ERR_UNDEFINED_FUNCTION,      // Function not defined
    TYPE_ERR_UNDEFINED_TYPE,          // Type not defined
    TYPE_ERR_UNDEFINED_MEMBER,        // Struct member not defined
    TYPE_ERR_REDEFINITION,            // Symbol already defined
    TYPE_ERR_INVALID_OPERATION,       // Invalid operation for types
    TYPE_ERR_INVALID_CALL,            // Invalid function call
    TYPE_ERR_ARGUMENT_COUNT,          // Wrong number of arguments
    TYPE_ERR_ARGUMENT_TYPE,           // Wrong argument type
    TYPE_ERR_RETURN_TYPE,             // Return type mismatch
    TYPE_ERR_MISSING_RETURN,          // Missing return statement
    TYPE_ERR_NOT_CALLABLE,            // Expression is not callable
    TYPE_ERR_NOT_INDEXABLE,           // Expression is not indexable
    TYPE_ERR_NOT_ASSIGNABLE,          // Cannot assign to expression
    TYPE_ERR_CONST_ASSIGNMENT,        // Cannot assign to const
    TYPE_ERR_UNINITIALIZED,           // Variable used before initialization
    TYPE_ERR_UNREACHABLE,             // Unreachable code
    TYPE_ERR_BREAK_OUTSIDE_LOOP,      // Break outside loop
    TYPE_ERR_CONTINUE_OUTSIDE_LOOP,   // Continue outside loop
    TYPE_ERR_GENERIC,                 // Generic type error
    TYPE_ERR_IGNORED_RESULT,          // Result value discarded without an explicit binding
    TYPE_WARN_INFINITE_LOOP_TRUE,     // while(true)/for(;;) without break/return
    TYPE_WARN_INFINITE_LOOP_COND,     // Loop with unmodified condition variable
};

/**
 * @brief Type error information
 */
struct TypeError {
    TypeErrorSeverity severity;
    TypeErrorCode code;
    const char* message;
    Location location;
    const Type* expected;       // Expected type (nullable)
    const Type* actual;         // Actual type (nullable)
};

// ============================================================================
// Type Checker Context
// ============================================================================

/**
 * @brief Function context for tracking return types
 */
struct FunctionContext {
    Type* return_type;              // Expected return type
    bool has_return;                // Whether function has explicit return
    bool all_paths_return;          // Whether all code paths return
    const char* name;               // Function name for error messages
    struct FunctionContext* parent; // For nested functions/lambdas
};

/**
 * @brief Loop context for break/continue validation
 */
struct LoopContext {
    int depth;                      // Nesting depth
    bool has_break;                 // Track if break statement exists in loop
    bool has_return;                // Track if return statement exists in loop
    struct LoopContext* parent;     // Parent loop context
};

/**
 * @brief Type comparison cache entry for performance
 * 
 * Caches the result of expensive type comparisons to avoid
 * repeated work when the same types are compared multiple times.
 */
struct TypeCacheEntry {
    uint32_t type1_id;              // First type ID
    uint32_t type2_id;              // Second type ID
    bool compatible;                // Cached compatibility result
    uint32_t access_count;          // Number of cache hits
};

/**
 * @brief Variable initializer cache entry
 *
 * Tracks the source initializer expression currently associated with a local
 * symbol while type checking. This lets the checker recover "fresh literal"
 * provenance without overloading generic symbol metadata slots.
 */
struct VarInitCacheEntry {
    Symbol* symbol;                 // Variable symbol (key)
    const ASTExpr* initializer;     // Latest known initializer expression
};

/**
 * @brief Performance statistics for type checking
 */
struct TypeCheckerStats {
    size_t cache_hits;              // Type cache hits
    size_t cache_misses;            // Type cache misses
    size_t fast_path_hits;          // Fast path for primitives
    size_t total_checks;            // Total type checks
};

/**
 * @brief Generic context for tracking type parameters in scope
 * 
 * When type-checking inside a generic function or struct, this context
 * tracks which type parameters are in scope and their constraints.
 */
struct GenericContext {
    const char** param_names;       // Type parameter names
    size_t* param_name_lengths;     // Lengths of parameter names
    Type** param_types;             // Type variable for each parameter
    Type** param_constraints;       // Constraint type for each parameter (nullable)
    size_t param_count;             // Number of type parameters
    struct GenericContext* parent;  // Parent context for nested generics
};

/**
 * @brief Type checker state and context
 */
struct TypeChecker {
    vj::semantic::SemanticDeclarationCatalogue* declarations; // Borrowed admission owner
    TypeContext* types;         // Type context for creating types
    const SymbolTable* symbols; // Read-only name resolution, including accepted declarations
    SymbolTable* definitions;   // Candidate-owned definitions and lexical scope changes
    Arena* arena;               // Arena for allocations
    VJModuleLoader* module_loader; // Borrowed loader for imported-module resolution
    vj::PackageCompilationSession* package_session; // Borrowed canonical package interface
    std::vector<CheckedCallFact>* checked_call_facts = nullptr; // Borrowed publication owner
    std::unordered_set<CheckedCallFactKey, CheckedCallFactKeyHash>* checked_call_fact_keys = nullptr; // Borrowed dedupe owner
    std::vector<CheckedBodyFact>* checked_body_facts = nullptr; // Borrowed publication owner
    std::unordered_set<CheckedBodyFactKey, CheckedBodyFactKeyHash>* checked_body_fact_keys = nullptr; // Borrowed dedupe owner
    std::unordered_map<const ASTFuncDecl*, std::vector<size_t>>* checked_body_fact_indices = nullptr; // Borrowed owner index
    std::unordered_map<const ASTFuncDecl*, CheckedBodySummary>* checked_body_summaries = nullptr; // Borrowed lowering summary
    std::unordered_map<const ASTDecl*, CheckedBodySummary>* checked_global_summaries = nullptr; // Borrowed global initializer summaries
    // Statement order is published while the checker recursively visits the
    // body. This avoids a second AST traversal at function completion.
    // These are heap-owned because TypeChecker has a legacy C-style lifecycle
    // that zeroes the aggregate during init/destroy. Keeping non-trivial STL
    // objects inline would make that lifecycle undefined behaviour.
    std::vector<const ASTStmt*>* checked_statement_stack = nullptr;
    std::unordered_map<const ASTStmt*, std::uint32_t>* checked_statement_child_ordinals = nullptr;
    const ASTFuncDecl* current_function_decl = nullptr; // Borrowed semantic body owner
    const ASTDecl* current_global_decl = nullptr; // Borrowed global initializer owner
    const char* source_path;    // Current source file path for relative module recovery
    const ASTProgram* current_program; // Owning program for comptime evaluation
    
    // Function context stack
    FunctionContext* current_function;
    
    // Loop context stack
    LoopContext* current_loop;
    
    // Generic context stack (for type parameters in scope)
    GenericContext* current_generic;

    // Receiver context while checking an impl method.  Impl methods without
    // an explicit `self` parameter still expose `self` and `this` in their
    // bodies; the semantic analyzer has already resolved this receiver type.
    Type* current_method_receiver;
    bool in_method_context;

    // Active flow narrowings for conditional branches
    TypeGuardContext guard_context;
    
    // Error tracking
    TypeError* errors;
    size_t error_count;
    size_t error_capacity;
    
    // Performance optimization - Type comparison cache
    TypeCacheEntry* type_cache;
    size_t type_cache_size;
    size_t type_cache_capacity;
    
    // Variable initializer provenance cache
    VarInitCacheEntry* var_init_cache;
    size_t var_init_cache_size;
    size_t var_init_cache_capacity;
    
    // Statistics
    size_t expressions_checked;
    size_t statements_checked;
    size_t declarations_checked;
    size_t literals_checked;
    size_t type_errors;
    size_t type_warnings;
    
    // Recursion protection
    int type_resolution_depth;      // Current recursion depth
    int max_type_resolution_depth;  // Maximum allowed depth (default 100)
    unsigned function_completion_depth; // Bounded dependency-ordered result inference
    
    // Performance statistics
    TypeCheckerStats perf_stats;
};

// ============================================================================
// Type Checker Initialization
// ============================================================================

/**
 * @brief Initialize a type checker
 * @param checker The checker to initialize
 * @param types Type context for type creation
 * @param symbols Symbol table for name resolution (can be NULL for expression-only checking)
 * @param arena Arena for allocations
 * @return true on success
 */
bool type_checker_init(TypeChecker* checker, TypeContext* types,
                       SymbolTable* symbols, Arena* arena);
void type_checker_set_module_loader(TypeChecker* checker, VJModuleLoader* module_loader);
void type_checker_set_package_session(TypeChecker* checker,
                                      vj::PackageCompilationSession* package_session);
void type_checker_set_checked_call_facts(TypeChecker* checker,
                                         std::vector<CheckedCallFact>* facts,
                                         std::unordered_set<CheckedCallFactKey, CheckedCallFactKeyHash>* keys);
void type_checker_set_checked_body_facts(TypeChecker* checker,
                                         std::vector<CheckedBodyFact>* facts,
    std::unordered_set<CheckedBodyFactKey, CheckedBodyFactKeyHash>* keys,
    std::unordered_map<const ASTFuncDecl*, std::vector<size_t>>* indices,
    std::unordered_map<const ASTFuncDecl*, CheckedBodySummary>* summaries,
    std::unordered_map<const ASTDecl*, CheckedBodySummary>* global_summaries);
void type_checker_set_source_path(TypeChecker* checker, const char* source_path);

/**
 * @brief Destroy a type checker (frees internal structures)
 * @param checker The checker to destroy
 */
void type_checker_destroy(TypeChecker* checker);

/**
 * @brief Reset type checker for reuse (clears errors and stats)
 * @param checker The checker to reset
 */
void type_checker_reset(TypeChecker* checker);

// ============================================================================
// Program/Module Type Checking
// ============================================================================

/**
 * @brief Type check an entire program
 * @param checker The type checker
 * @param program The program to check
 * @return true if no type errors were found
 */
bool type_check_program(TypeChecker* checker, const ASTProgram* program);

// ============================================================================
// Declaration Type Checking
// ============================================================================

/**
 * @brief Type check a declaration
 * @param checker The type checker
 * @param decl The declaration to check
 * @return true if no errors
 */
bool type_check_decl(TypeChecker* checker, const ASTDecl* decl);

/**
 * @brief Type check a variable declaration
 * @param checker The type checker
 * @param decl The variable declaration
 * @return true if no errors
 */
bool type_check_var_decl(TypeChecker* checker, const ASTVarDecl* decl, Location loc);

/**
 * @brief Type check a function declaration
 * @param checker The type checker
 * @param decl The function declaration
 * @return true if no errors
 */
bool type_check_func_decl(TypeChecker* checker, const ASTFuncDecl* decl, Location loc);

/**
 * @brief Type check a destructuring declaration
 * @param checker The type checker
 * @param decl The destructuring declaration
 * @return true if no errors
 */
bool type_check_destruct_decl(TypeChecker* checker, const ASTDestructDecl* decl, Location loc);

// ============================================================================
// Statement Type Checking
// ============================================================================

/**
 * @brief Type check a statement
 * @param checker The type checker
 * @param stmt The statement to check
 * @return true if no errors
 */
bool type_check_stmt(TypeChecker* checker, const ASTStmt* stmt);

/**
 * @brief Type check an expression statement
 * @param checker The type checker
 * @param stmt The expression statement
 * @return true if no errors
 */
bool type_check_expr_stmt(TypeChecker* checker, const ASTStmt* stmt);

/**
 * @brief Type check a block statement
 * @param checker The type checker
 * @param stmt The block statement
 * @return true if no errors
 */
bool type_check_block_stmt(TypeChecker* checker, const ASTStmt* stmt);

/**
 * @brief Type check an if statement
 * @param checker The type checker
 * @param stmt The if statement
 * @return true if no errors
 */
bool type_check_if_stmt(TypeChecker* checker, const ASTStmt* stmt);

/**
 * @brief Type check a while statement
 * @param checker The type checker
 * @param stmt The while statement
 * @return true if no errors
 */
bool type_check_while_stmt(TypeChecker* checker, const ASTStmt* stmt);

/**
 * @brief Type check a for statement
 * @param checker The type checker
 * @param stmt The for statement
 * @return true if no errors
 */
bool type_check_for_stmt(TypeChecker* checker, const ASTStmt* stmt);
bool type_check_for_in_stmt(TypeChecker* checker, const ASTStmt* stmt);

/**
 * @brief Type check a return statement
 * @param checker The type checker
 * @param stmt The return statement
 * @return true if no errors
 */
bool type_check_return_stmt(TypeChecker* checker, const ASTStmt* stmt);

/**
 * @brief Type check a break statement
 * @param checker The type checker
 * @param stmt The break statement
 * @return true if no errors
 */
bool type_check_break_stmt(TypeChecker* checker, const ASTStmt* stmt);

/**
 * @brief Type check a continue statement
 * @param checker The type checker
 * @param stmt The continue statement
 * @return true if no errors
 */
bool type_check_continue_stmt(TypeChecker* checker, const ASTStmt* stmt);

// ============================================================================
// Expression Type Checking
// ============================================================================

/**
 * @brief Check the type of an expression
 * @param checker The type checker
 * @param expr The expression to check
 * @return The type of the expression, or error type on failure
 */
Type* type_check_expr(TypeChecker* checker, const ASTExpr* expr);

/**
 * @brief Check the type of a literal expression
 * @param checker The type checker
 * @param expr The literal expression to check
 * @return The type of the literal
 */
Type* type_check_literal(TypeChecker* checker, const ASTExpr* expr);

/**
 * @brief Check the type of an integer literal
 * @param checker The type checker
 * @param expr The integer expression
 * @return The int type
 */
Type* type_check_integer(TypeChecker* checker, const ASTExpr* expr);

/**
 * @brief Check the type of a float literal
 * @param checker The type checker
 * @param expr The float expression
 * @return The float type
 */
Type* type_check_float(TypeChecker* checker, const ASTExpr* expr);

/**
 * @brief Check the type of a string literal
 * @param checker The type checker
 * @param expr The string expression
 * @return The string type
 */
Type* type_check_string(TypeChecker* checker, const ASTExpr* expr);

/**
 * @brief Check the type of a boolean literal
 * @param checker The type checker
 * @param expr The boolean expression
 * @return The bool type
 */
Type* type_check_bool(TypeChecker* checker, const ASTExpr* expr);

/**
 * @brief Check the type of a null literal
 * @param checker The type checker
 * @param expr The null expression
 * @return The null type
 */
Type* type_check_null(TypeChecker* checker, const ASTExpr* expr);

/**
 * @brief Check the type of an array literal
 * @param checker The type checker
 * @param expr The array expression
 * @return The array type (element type inferred from elements)
 */
Type* type_check_array_literal(TypeChecker* checker, const ASTExpr* expr);

/**
 * @brief Check the type of an identifier expression
 * @param checker The type checker
 * @param expr The identifier expression
 * @return The type of the identifier, or error type if not found
 */
Type* type_check_identifier(TypeChecker* checker, const ASTExpr* expr);

/**
 * @brief Check the type of a function call expression
 * @param checker The type checker
 * @param expr The call expression
 * @return The return type of the function
 */
Type* type_check_call(TypeChecker* checker, const ASTExpr* expr);

/**
 * @brief Check the type of a member access expression
 * @param checker The type checker
 * @param expr The member expression
 * @return The type of the member
 */
Type* type_check_member(TypeChecker* checker, const ASTExpr* expr);

/**
 * @brief Check the type of an index expression
 * @param checker The type checker
 * @param expr The index expression
 * @return The element type
 */
Type* type_check_index(TypeChecker* checker, const ASTExpr* expr);

/**
 * @brief Check the type of an assignment expression
 * @param checker The type checker
 * @param expr The assignment expression
 * @return The type of the assigned value
 */
Type* type_check_assignment(TypeChecker* checker, const ASTExpr* expr);

/**
 * @brief Check the type of a lambda expression
 * @param checker The type checker
 * @param expr The lambda expression
 * @return The function type of the lambda
 */
Type* type_check_lambda(TypeChecker* checker, const ASTExpr* expr);

/**
 * @brief Check the type of a struct literal expression
 * @param checker The type checker
 * @param expr The struct literal expression
 * @return The struct type
 */
Type* type_check_struct_literal(TypeChecker* checker, const ASTExpr* expr);

// ============================================================================
// Binary/Unary Expression Type Checking
// ============================================================================

/**
 * @brief Check the type of a binary expression
 * @param checker The type checker
 * @param expr The binary expression
 * @return The result type of the binary operation
 */
Type* type_check_binary(TypeChecker* checker, const ASTExpr* expr);

/**
 * @brief Check the type of a unary expression
 * @param checker The type checker
 * @param expr The unary expression
 * @return The result type of the unary operation
 */
Type* type_check_unary(TypeChecker* checker, const ASTExpr* expr);

/**
 * @brief Check the type of a ternary expression
 * @param checker The type checker
 * @param expr The ternary expression
 * @return The common type of then/else branches
 */
Type* type_check_ternary(TypeChecker* checker, const ASTExpr* expr);

// ============================================================================
// Error Handling
// ============================================================================

/**
 * @brief Add a type error
 * @param checker The type checker
 * @param severity Error severity
 * @param code Error code
 * @param message Error message
 * @param location Source location
 * @param expected Expected type (nullable)
 * @param actual Actual type (nullable)
 */
void type_checker_add_error(TypeChecker* checker, TypeErrorSeverity severity,
                            TypeErrorCode code, const char* message, Location location,
                            const Type* expected, const Type* actual);

/**
 * @brief Add a type error with formatted message
 * @param checker The type checker
 * @param severity Error severity
 * @param code Error code
 * @param location Source location
 * @param expected Expected type (nullable)
 * @param actual Actual type (nullable)
 * @param fmt Format string
 * @param ... Format arguments
 */
void type_checker_add_error_fmt(TypeChecker* checker, TypeErrorSeverity severity,
                                TypeErrorCode code, Location location,
                                const Type* expected, const Type* actual,
                                const char* fmt, ...);

/**
 * @brief Check if type checker has errors
 * @param checker The type checker
 * @return true if there are errors
 */
bool type_checker_has_errors(const TypeChecker* checker);

/**
 * @brief Check if type checker has warnings
 * @param checker The type checker
 * @return true if there are warnings
 */
bool type_checker_has_warnings(const TypeChecker* checker);

/**
 * @brief Get the number of errors
 * @param checker The type checker
 * @return Number of errors
 */
size_t type_checker_error_count(const TypeChecker* checker);

/**
 * @brief Get an error by index
 * @param checker The type checker
 * @param index Error index
 * @return Pointer to error, or NULL if index out of bounds
 */
const TypeError* type_checker_get_error(const TypeChecker* checker, size_t index);

/**
 * @brief Print all type errors to stderr
 * @param checker The type checker
 */
void type_checker_print_errors(const TypeChecker* checker);

// ============================================================================
// Utility Functions
// ============================================================================

/**
 * @brief Check if a type is valid for arithmetic operations
 * @param type The type to check
 * @return true if type can be used in arithmetic
 */
bool type_is_arithmetic(const Type* type);

/**
 * @brief Check if a type is valid for comparison operations
 * @param type The type to check
 * @return true if type can be compared
 */
bool type_is_comparable(const Type* type);

/**
 * @brief Check if a type is valid for equality comparison
 * @param type The type to check
 * @return true if type supports equality
 */
bool type_is_equatable(const Type* type);

/**
 * @brief Check if a type is valid for logical operations
 * @param type The type to check
 * @return true if type can be used in logical ops
 */
bool type_is_logical(const Type* type);

/**
 * @brief Get the result type of a binary operation
 * @param checker The type checker
 * @param op The operator token type
 * @param left Left operand type
 * @param right Right operand type
 * @return Result type, or error type if invalid
 */
Type* type_binary_result(TypeChecker* checker, VJTokenType op,
                         const Type* left, const Type* right);

/**
 * @brief Get the result type of a unary operation
 * @param checker The type checker
 * @param op The operator token type
 * @param operand Operand type
 * @return Result type, or error type if invalid
 */
Type* type_unary_result(TypeChecker* checker, VJTokenType op, const Type* operand);

// ============================================================================
// Function/Loop Context Management
// ============================================================================

/**
 * @brief Enter a function context
 * @param checker The type checker
 * @param return_type Expected return type
 * @param name Function name for error messages
 */
void type_checker_enter_function(TypeChecker* checker, Type* return_type, const char* name);

/**
 * @brief Exit the current function context
 * @param checker The type checker
 */
void type_checker_exit_function(TypeChecker* checker);

/**
 * @brief Enter a loop context
 * @param checker The type checker
 */
void type_checker_enter_loop(TypeChecker* checker);

/**
 * @brief Exit the current loop context
 * @param checker The type checker
 */
void type_checker_exit_loop(TypeChecker* checker);

/**
 * @brief Check if currently inside a function
 * @param checker The type checker
 * @return true if inside a function
 */
bool type_checker_in_function(const TypeChecker* checker);

/**
 * @brief Check if currently inside a loop
 * @param checker The type checker
 * @return true if inside a loop
 */
bool type_checker_in_loop(const TypeChecker* checker);

/**
 * @brief Get the current function's expected return type
 * @param checker The type checker
 * @return The return type, or NULL if not in a function
 */
Type* type_checker_current_return_type(const TypeChecker* checker);

// ============================================================================
// Type Resolution from AST
// ============================================================================

/**
 * @brief Resolve a type annotation string to a Type
 * @param checker The type checker
 * @param type_name Type name string
 * @param name_length Length of type name
 * @return The resolved type, or error type if not found
 */
Type* type_checker_resolve_type(TypeChecker* checker, const char* type_name, size_t name_length);

/**
 * @brief Resolve an ASTTypeExpr to a Type
 * 
 * Converts AST type expressions (from parsing) into actual Type objects.
 * Handles primitives, named types, generics, arrays, functions, nullable, unions.
 * 
 * @param checker The type checker
 * @param type_expr The AST type expression to resolve
 * @return The resolved type, or error type if resolution fails
 */
Type* type_checker_resolve_type_expr(TypeChecker* checker, const ASTTypeExpr* type_expr);

/**
 * @brief Get the error code name as a string
 * @param code The error code
 * @return String representation of the error code
 */
const char* type_error_code_name(TypeErrorCode code);

// ============================================================================
// Performance Optimization Functions
// ============================================================================

/**
 * @brief Check type compatibility with caching
 * @param checker The type checker
 * @param type1 First type
 * @param type2 Second type
 * @return true if types are compatible (uses cache)
 */
bool type_checker_types_compatible_cached(TypeChecker* checker, 
                                          const Type* type1, const Type* type2);

/**
 * @brief Get performance statistics
 * @param checker The type checker
 * @return Pointer to performance statistics
 */
const TypeCheckerStats* type_checker_get_stats(const TypeChecker* checker);

/**
 * @brief Print performance statistics
 * @param checker The type checker
 */
void type_checker_print_stats(const TypeChecker* checker);

/**
 * @brief Clear performance caches
 * @param checker The type checker
 */
void type_checker_clear_caches(TypeChecker* checker);

// ============================================================================
// Generic Type Checking
// ============================================================================

/**
 * @brief Enter a generic context with type parameters
 * @param checker The type checker
 * @param param_names Array of type parameter names
 * @param param_name_lengths Array of name lengths
 * @param param_constraints Array of constraint types (can contain NULLs)
 * @param param_count Number of type parameters
 * @return The created generic context, or NULL on failure
 */
GenericContext* type_checker_enter_generic(TypeChecker* checker,
                                           const char** param_names,
                                           const size_t* param_name_lengths,
                                           Type** param_constraints,
                                           size_t param_count);

/**
 * @brief Exit the current generic context
 * @param checker The type checker
 */
void type_checker_exit_generic(TypeChecker* checker);

/**
 * @brief Look up a type parameter by name in the current generic context
 * @param checker The type checker
 * @param name Type parameter name
 * @param name_length Length of the name
 * @return The type variable for this parameter, or NULL if not found
 */
Type* type_checker_lookup_type_param(TypeChecker* checker,
                                     const char* name, size_t name_length);

/**
 * @brief Check if currently inside a generic context
 * @param checker The type checker
 * @return true if inside a generic function/struct
 */
bool type_checker_in_generic_context(const TypeChecker* checker);

/**
 * @brief Infer type arguments for a generic function call
 * 
 * Given a generic function type and the actual argument types, infer
 * the type arguments that make the call valid.
 * 
 * @param checker The type checker
 * @param generic_func The generic function type
 * @param arg_types Array of argument types from the call
 * @param arg_count Number of arguments
 * @param out_type_args Output: inferred type arguments (caller allocates)
 * @param type_arg_capacity Capacity of out_type_args
 * @return Number of type arguments inferred, or 0 on failure
 */
size_t type_checker_infer_type_args(TypeChecker* checker,
                                    Type* generic_func,
                                    Type** arg_types,
                                    size_t arg_count,
                                    Type** out_type_args,
                                    size_t type_arg_capacity);

/**
 * @brief Report a generic-specific error
 * @param checker The type checker
 * @param code Error code
 * @param location Source location
 * @param message Error message format
 * @param ... Format arguments
 */
void type_checker_generic_error(TypeChecker* checker,
                                TypeErrorCode code,
                                Location location,
                                const char* message, ...);

#endif // VJ_TYPE_CHECKER_H

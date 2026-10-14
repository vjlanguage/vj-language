/**
 * @file comptime_eval.h
 * @brief Compile-time expression evaluator
 *
 * Provides constant folding and compile-time evaluation for expressions
 * marked with 'comptime' keyword. Supports:
 * - Integer arithmetic
 * - Float arithmetic
 * - Boolean operations
 * - String concatenation
 * - Array/tuple literals
 */

#ifndef VJ_COMPTIME_EVAL_HPP
#define VJ_COMPTIME_EVAL_HPP

#include "vj/ast.hpp"
#include "vj/arena.hpp"
#include <stdbool.h>
#include <stdint.h>

struct VJModuleLoader;

// ============================================================================
// Compile-Time Value Types
// ============================================================================

/**
 * @brief Kind of compile-time value
 */
enum ComptimeValueKind {
    COMPTIME_INT,           // Integer value
    COMPTIME_FLOAT,         // Float value
    COMPTIME_BOOL,          // Boolean value
    COMPTIME_STRING,        // String value
    COMPTIME_NULL,          // Null value
    COMPTIME_ARRAY,         // Array of values
    COMPTIME_TUPLE,         // Tuple of values
    COMPTIME_OBJECT,        // Object with named fields
    COMPTIME_FUNCTION,      // Lambda/function value with captured bindings
    COMPTIME_ERROR,         // Evaluation error
};

/**
 * @brief Compile-time value
 */
struct ComptimeValue;

struct ComptimeStringValue {
    const char* data;
    size_t length;
};

struct ComptimeArrayValue {
    ComptimeValue* elements;
    size_t count;
};

struct ComptimeObjectValue {
    const char** names;
    size_t* name_lengths;
    ComptimeValue* values;
    size_t count;
    const char* type_name;
    size_t type_name_length;
    bool is_struct;
};

struct ComptimeFunctionValue {
    const ASTLambdaExpr* lambda;
    const char** capture_names;
    size_t* capture_name_lengths;
    ComptimeValue* capture_values;
    size_t capture_count;
};

struct ComptimeErrorValue {
    const char* message;
};

struct ComptimeValue {
    ComptimeValueKind kind;
    union {
        int64_t int_val;
        double float_val;
        bool bool_val;
        ComptimeStringValue string_val;
        ComptimeArrayValue array_val;
        ComptimeObjectValue object_val;
        ComptimeFunctionValue function_val;
        ComptimeErrorValue error;
    } as;
};

struct ComptimeBinding {
    const char* name;
    size_t name_length;
    bool is_mutable;
    ComptimeValue value;
};

// ============================================================================
// Evaluator Context
// ============================================================================

/**
 * @brief Compile-time evaluation context
 */
struct ComptimeContext {
    Arena* arena;           // Memory arena for allocations
    bool had_error;         // Error flag
    const char* error_msg;  // Error message
    const ASTProgram* program;
    VJModuleLoader* module_loader; // Borrowed loader for imported comptime functions
    ComptimeBinding* bindings;
    size_t binding_count;
    size_t binding_capacity;
    size_t call_depth;
};

// ============================================================================
// Public API
// ============================================================================

/**
 * @brief Initialize compile-time evaluation context
 */
ComptimeContext comptime_context_init(Arena* arena);
void comptime_context_set_program(ComptimeContext* ctx, const ASTProgram* program);
void comptime_context_set_module_loader(ComptimeContext* ctx, VJModuleLoader* module_loader);

/**
 * @brief Evaluate a compile-time expression
 * @param ctx The evaluation context
 * @param expr The expression to evaluate
 * @return The evaluated value
 */
ComptimeValue comptime_eval_expr(ComptimeContext* ctx, ASTExpr* expr);

/**
 * @brief Check if an expression can be evaluated at compile time
 * @param expr The expression to check
 * @return true if the expression is compile-time constant
 */
bool comptime_is_constant(ASTExpr* expr);

/**
 * @brief Convert compile-time value to AST expression
 * @param arena Memory arena for allocation
 * @param value The value to convert
 * @param loc Source location for the new expression
 * @return New AST expression node
 */
ASTExpr* comptime_value_to_expr(Arena* arena, ComptimeValue value, Location loc);

/**
 * @brief Create an error value
 */
ComptimeValue comptime_error(const char* message);

/**
 * @brief Create an integer value
 */
ComptimeValue comptime_int(int64_t value);

/**
 * @brief Create a float value
 */
ComptimeValue comptime_float(double value);

/**
 * @brief Create a boolean value
 */
ComptimeValue comptime_bool(bool value);

/**
 * @brief Create a string value
 */
ComptimeValue comptime_string(const char* data, size_t length);

/**
 * @brief Create a null value
 */
ComptimeValue comptime_null(void);

#endif // VJ_COMPTIME_EVAL_H

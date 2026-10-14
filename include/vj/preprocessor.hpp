#ifndef VJ_PREPROCESSOR_HPP
#define VJ_PREPROCESSOR_HPP

#include <stdbool.h>
#include <stddef.h>
#include "token.hpp"
#include "vj/arena.hpp"
#include "lexer.hpp"

/**
 * Preprocessor Macro
 * Represents a #define macro with optional parameters
 */
struct PreprocessorMacro {
    const char* name;           // Macro name
    const char* value;          // Replacement text
    const char* const* parameters; // Read-only parameter names (NULL if object-like macro)
    size_t param_count;         // Number of parameters
    bool is_function_like;      // true if function-like macro
    bool is_variadic;           // true if macro accepts ... (varargs)
    size_t line;                // Line where defined
    const char* filename;       // File where defined
};

/**
 * Conditional State
 * Tracks state of #if/#elif/#else/#endif blocks
 */
enum ConditionalState {
    COND_STATE_NONE,            // Not in conditional block
    COND_STATE_IF_TRUE,         // In #if block, condition is true
    COND_STATE_IF_FALSE,        // In #if block, condition is false
    COND_STATE_ELIF_TRUE,       // In #elif block, condition is true
    COND_STATE_ELIF_FALSE,      // In #elif block, condition is false
    COND_STATE_ELSE_TRUE,       // In #else block, enabled
    COND_STATE_ELSE_FALSE       // In #else block, disabled
};

/**
 * Conditional Context
 * Tracks nesting of conditional blocks
 */
struct ConditionalContext {
    ConditionalState state;
    bool has_taken_branch;      // true if any branch has been taken
    size_t line;                // Line number where block started
    struct ConditionalContext* parent;  // Enclosing conditional
};

/**
 * Preprocessor Performance Metrics
 */
struct PreprocessorMetrics {
    size_t macro_expansions;        // Total number of macro expansions
    size_t function_macro_calls;    // Function-like macro invocations
    size_t conditional_evaluations; // #if/#elif evaluations
    size_t lines_processed;         // Total lines processed
    size_t lines_skipped;           // Lines skipped due to conditionals
    size_t macro_lookups;           // Macro table lookups
    size_t macro_collisions;        // Hash table collisions
};

/**
 * Preprocessor
 * Main preprocessor state
 */
struct Preprocessor {
    Arena* arena;               // Memory arena
    PreprocessorMacro** macros; // Hash table of macros
    size_t macro_capacity;      // Capacity of macro table
    size_t macro_count;         // Number of defined macros
    ConditionalContext* conditional_stack; // Stack of nested conditionals
    bool skip_mode;             // true if currently skipping code
    const char* current_file;   // Current file being processed
    size_t current_line;        // Current line number
    char** error_messages;      // Array of error messages
    size_t error_count;         // Number of errors
    size_t error_capacity;      // Capacity of error array
    PreprocessorMetrics metrics; // Performance metrics
};

/**
 * Initialize preprocessor
 */
Preprocessor* preprocessor_create(Arena* arena);

/**
 * Destroy preprocessor and free resources
 */
void preprocessor_destroy(Preprocessor* pp);

/**
 * Define a macro
 * Returns true on success, false if macro already defined
 */
bool preprocessor_define(Preprocessor* pp, const char* name, const char* value);

/**
 * Define a function-like macro
 */
bool preprocessor_define_function(Preprocessor* pp, const char* name,
                                  const char* value, const char* const* params,
                                  size_t param_count, bool is_variadic);

/**
 * Undefine a macro
 */
void preprocessor_undef(Preprocessor* pp, const char* name);

/**
 * Check if a macro is defined
 */
bool preprocessor_is_defined(Preprocessor* pp, const char* name);

/**
 * Get macro value (returns NULL if not defined)
 */
const char* preprocessor_get_macro(Preprocessor* pp, const char* name);

/**
 * Get macro definition (returns NULL if not defined)
 * Unlike preprocessor_get_macro, this returns the full macro struct
 * so callers can check is_function_like, parameters, etc.
 */
PreprocessorMacro* preprocessor_find_macro(Preprocessor* pp, const char* name);

/**
 * Expand macros in text
 * Returns newly allocated string with macros expanded
 */
char* preprocessor_expand(Preprocessor* pp, const char* text);

/**
 * Process conditional directive (#if, #elif, #else, #endif)
 * Returns true if should continue processing, false if should skip
 */
bool preprocessor_process_if(Preprocessor* pp, const char* condition);
bool preprocessor_process_elif(Preprocessor* pp, const char* condition);
bool preprocessor_process_else(Preprocessor* pp);
bool preprocessor_process_endif(Preprocessor* pp);

/**
 * Evaluate preprocessor condition
 * Supports: defined(MACRO), &&, ||, !, ==, !=, <, >, <=, >=
 */
bool preprocessor_eval_condition(Preprocessor* pp, const char* condition);

/**
 * Check if currently in skip mode (inside false conditional)
 */
bool preprocessor_is_skipping(Preprocessor* pp);

/**
 * Add predefined macros
 */
void preprocessor_add_predefined_macros(Preprocessor* pp, const char* filename);

/**
 * Get error messages
 */
const char** preprocessor_get_errors(Preprocessor* pp, size_t* count);

/**
 * Clear all errors
 */
void preprocessor_clear_errors(Preprocessor* pp);

/**
 * Process a preprocessor directive token
 * Returns true if token was consumed, false otherwise
 */
bool preprocessor_process_directive(Preprocessor* pp, Lexer* lexer, const Token* token);

/**
 * Get performance metrics
 */
const PreprocessorMetrics* preprocessor_get_metrics(Preprocessor* pp);

/**
 * Print performance metrics to stdout
 */
void preprocessor_print_metrics(Preprocessor* pp);

/**
 * Reset performance metrics
 */
void preprocessor_reset_metrics(Preprocessor* pp);

#endif // VJ_PREPROCESSOR_H

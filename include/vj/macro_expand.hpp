/**
 * @file macro_expand.h
 * @brief Language macro AST expansion
 *
 * Provides module-local language macro storage and AST expansion. Arguments
 * and bodies are parsed AST expressions; expansion deep-clones the body and
 * structurally substitutes arguments before semantic analysis.
 */

#ifndef VJ_MACRO_EXPAND_HPP
#define VJ_MACRO_EXPAND_HPP

#include "vj/ast.hpp"
#include "vj/arena.hpp"
#include <stdbool.h>

// ============================================================================
// Macro Definition Storage
// ============================================================================

/**
 * @brief Single macro definition
 */
struct MacroDef {
    const char* name;           // Macro name
    size_t name_length;
    ASTParam* params;           // Macro parameters
    size_t param_count;
    ASTStmt* body;              // Parser-owned expression-only macro body
    struct MacroDef* next;      // Link for hash table chaining
};

/**
 * @brief Macro environment / table
 */
struct MacroEnv {
    MacroDef** buckets;         // Hash table buckets
    size_t bucket_count;
    size_t count;               // Number of macros
    Arena* arena;               // Memory arena
};

// ============================================================================
// Expansion Context
// ============================================================================

/**
 * @brief Lexical bindings active while substituting a macro template.
 *
 * The context stores this as a non-owning pointer. The scope objects are
 * stack-owned by the recursive substitution walk and never escape it.
 */
struct MacroBindingScope {
    const ASTParam* params;
    size_t param_count;
    const struct MacroBindingScope* parent;
};

/**
 * @brief Context for macro expansion
 */
struct MacroExpandContext {
    MacroEnv* env;              // Macro definitions
    Arena* arena;               // Memory arena for new nodes
    bool had_error;             // Error flag
    const char* error_msg;      // Error message
    Location error_location;    // Invocation/definition location for diagnostics
    const struct MacroBindingScope*
        substitution_scope; // Non-owning lexical bindings during substitution
    const char** expansion_names; // Active macro invocation names for recursion diagnostics
    size_t* expansion_name_lengths;
    size_t expansion_stack_count;
    size_t expansion_stack_capacity;
    int expansion_depth;        // Track recursion depth
    int max_expansion_depth;    // Maximum active expansion depth (default: 100)
    size_t traversal_depth;     // Active AST traversal depth
    size_t max_traversal_depth; // Maximum AST traversal depth (default: 512)
};

// ============================================================================
// Public API
// ============================================================================

/**
 * @brief Initialize macro environment
 */
MacroEnv* macro_env_create(Arena* arena);

/**
 * @brief Register a macro definition
 */
bool macro_env_define(MacroEnv* env, ASTMacroDecl* macro);

/**
 * @brief Look up a macro by name
 */
MacroDef* macro_env_lookup(MacroEnv* env, const char* name, size_t name_len);

/**
 * @brief Initialize expansion context
 */
MacroExpandContext macro_expand_context_init(MacroEnv* env, Arena* arena);

/**
 * @brief Expand a macro call expression
 * @param ctx The expansion context
 * @param call The macro call to expand
 * @return Expanded AST expression (or NULL on error)
 */
ASTExpr* macro_expand_call(MacroExpandContext* ctx, ASTMacroCallExpr* call, Location loc);

/**
 * @brief Expand all macro calls in an expression
 * @param ctx The expansion context
 * @param expr The expression to expand
 * @return Expression with macros expanded
 */
ASTExpr* macro_expand_expr(MacroExpandContext* ctx, ASTExpr* expr);

/**
 * @brief Expand all macro calls in a statement
 * @param ctx The expansion context
 * @param stmt The statement to expand
 * @return Statement with macros expanded
 */
ASTStmt* macro_expand_stmt(MacroExpandContext* ctx, ASTStmt* stmt);

/**
 * @brief Collect all macro definitions from a program
 * @param env Macro environment to populate
 * @param program The program to scan
 */
void macro_collect_definitions(MacroEnv* env, ASTProgram* program);

/**
 * @brief Expand all macros in a program
 * @param env Macro environment with definitions
 * @param program The program to expand
 * @param arena Memory arena for new nodes
 * @return true on success, false on error
 */
bool macro_expand_program(MacroEnv* env, ASTProgram* program, Arena* arena);

/** Expand a program while preserving detailed error state for diagnostics. */
bool macro_expand_program_with_context(MacroExpandContext* ctx, ASTProgram* program);

#endif // VJ_MACRO_EXPAND_H

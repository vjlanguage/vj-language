/**
 * @file scope.h
 * @brief Scope Resolution for vjlanguage
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 *
 * This header defines the scope system for managing lexical scopes
 * during semantic analysis. Scopes form a tree structure where each
 * scope has access to its parent scope's symbols.
 */

#ifndef VJ_SCOPE_HPP
#define VJ_SCOPE_HPP

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include "vj/hashtable.hpp"

// ============================================================================
// Forward Declarations
// ============================================================================

struct Symbol;  // Defined in symbol_table.h

// ============================================================================
// Source Location
// ============================================================================

/**
 * @brief Source location for error reporting
 */
struct SourceLocation {
    const char* filename;    ///< Source file name
    uint32_t line;           ///< Line number (1-based)
    uint32_t column;         ///< Column number (1-based)
    uint32_t offset;         ///< Byte offset in file
};

// ============================================================================
// Scope Types
// ============================================================================

/**
 * @brief Types of lexical scopes
 */
enum ScopeType {
    SCOPE_GLOBAL,         ///< Global/module scope
    SCOPE_FUNCTION,       ///< Function scope
    SCOPE_LAMBDA,         ///< Lambda/closure scope (for capture analysis)
    SCOPE_BLOCK,          ///< Generic block scope (if, match arms, etc.)
    SCOPE_LOOP,           ///< Loop scope (for, while, for-in) — enables break/continue validation
    SCOPE_STRUCT,         ///< Struct definition scope
    SCOPE_ENUM,           ///< Enum definition scope
    SCOPE_INTERFACE,      ///< Interface definition scope
};

// ============================================================================
// Scope Structure
// ============================================================================

/**
 * @brief Represents a lexical scope containing symbols
 *
 * Scopes form a tree structure where each scope has:
 * - A parent scope (except global scope)
 * - Zero or more child scopes
 * - A hash table of symbols defined in this scope
 */
struct Scope {
    ScopeType type;             ///< Type of scope
    HashTable* symbols;         ///< Symbols in this scope
    struct Scope* parent;       ///< Enclosing scope (NULL for global)
    struct Scope* children;     ///< First child scope
    struct Scope* last_child;   ///< Last child scope (for O(1) tail-append)
    struct Scope* next_sibling; ///< Next sibling scope
    uint32_t depth;             ///< Nesting depth (0 = global)
    uint32_t local_count;       ///< Number of local variables
    const char* name;           ///< Optional scope name (function name, etc.)
    SourceLocation location;    ///< Where the scope starts
};

// ============================================================================
// Scope Creation/Destruction
// ============================================================================

/**
 * @brief Create a new scope
 * @param type Type of scope
 * @param name Optional scope name (will be duplicated)
 * @param parent Parent scope (NULL for global)
 * @return New scope or NULL on failure
 */
Scope* scope_create(ScopeType type, const char* name, Scope* parent);

/**
 * @brief Destroy a scope and all its children
 * @param scope Scope to destroy
 *
 * This recursively destroys all child scopes and frees all symbols.
 */
void scope_destroy(Scope* scope);

// ============================================================================
// Scope Properties
// ============================================================================

/**
 * @brief Get scope type as string
 * @param type Scope type
 * @return String representation
 */
const char* scope_type_name(ScopeType type);

/**
 * @brief Check if scope is global
 * @param scope Scope to check
 * @return true if global scope
 */
bool scope_is_global(const Scope* scope);

/**
 * @brief Check if scope is a function scope
 * @param scope Scope to check
 * @return true if function scope
 */
bool scope_is_function(const Scope* scope);

/**
 * @brief Check if scope is a block scope
 * @param scope Scope to check
 * @return true if block scope
 */
bool scope_is_block(const Scope* scope);

/**
 * @brief Check if scope is a loop scope
 * @param scope Scope to check
 * @return true if loop scope (for, while, for-in)
 */
bool scope_is_loop(const Scope* scope);

/**
 * @brief Get the depth of a scope
 * @param scope Scope to check
 * @return Nesting depth (0 for global)
 */
uint32_t scope_depth(const Scope* scope);

/**
 * @brief Get the number of local variables in a scope
 * @param scope Scope to check
 * @return Number of locals
 */
uint32_t scope_local_count(const Scope* scope);

// ============================================================================
// Scope Navigation
// ============================================================================

/**
 * @brief Find the nearest enclosing scope of a specific type
 * @param scope Starting scope
 * @param type Type of scope to find
 * @return Found scope or NULL
 */
Scope* scope_find_enclosing(const Scope* scope, ScopeType type);

/**
 * @brief Find the nearest enclosing function scope
 * @param scope Starting scope
 * @return Function scope or NULL
 */
Scope* scope_find_function(const Scope* scope);

/**
 * @brief Find the global scope from any scope
 * @param scope Starting scope
 * @return Global scope
 */
Scope* scope_find_global(const Scope* scope);

/**
 * @brief Find a child scope by name
 * @param scope Parent scope to search from
 * @param name Name of the child scope to find
 * @return Found child scope or NULL
 */
Scope* scope_find_child_by_name(const Scope* scope, const char* name);

// ============================================================================
// Symbol Access (Low-level)
// ============================================================================

/**
 * @brief Check if a symbol exists in this scope only
 * @param scope Scope to check
 * @param name Symbol name
 * @return true if symbol exists in this scope
 */
bool scope_has_local(const Scope* scope, const char* name);

/**
 * @brief Check if a symbol exists in this scope or any parent
 * @param scope Scope to check
 * @param name Symbol name
 * @return true if symbol exists
 */
bool scope_has(const Scope* scope, const char* name);

/**
 * @brief Get a symbol from this scope only
 * @param scope Scope to search
 * @param name Symbol name
 * @return Symbol or NULL
 */
struct Symbol* scope_get_local(const Scope* scope, const char* name);

/**
 * @brief Get a symbol from this scope or any parent
 * @param scope Scope to search
 * @param name Symbol name
 * @return Symbol or NULL
 */
struct Symbol* scope_get(const Scope* scope, const char* name);

// ============================================================================
// Iteration
// ============================================================================

/**
 * @brief Callback for iterating over symbols
 */
using ScopeSymbolIterator = void(struct Symbol* symbol, void* userdata);

/**
 * @brief Iterate over all symbols in a scope
 * @param scope Scope to iterate
 * @param iter Callback function
 * @param userdata User data passed to callback
 */
void scope_foreach_symbol(const Scope* scope, ScopeSymbolIterator* iter, void* userdata);

/**
 * @brief Callback for iterating over child scopes
 */
using ScopeChildIterator = void(Scope* child, void* userdata);

/**
 * @brief Iterate over all child scopes
 * @param scope Parent scope
 * @param iter Callback function
 * @param userdata User data passed to callback
 */
void scope_foreach_child(const Scope* scope, ScopeChildIterator* iter, void* userdata);

// ============================================================================
// Debugging
// ============================================================================

/**
 * @brief Print scope hierarchy for debugging
 * @param scope Scope to print
 * @param indent Indentation level
 */
void scope_print(const Scope* scope, int indent);

/**
 * @brief Print all symbols in a scope
 * @param scope Scope to print
 */
void scope_print_symbols(const Scope* scope);

#endif // VJ_SCOPE_H

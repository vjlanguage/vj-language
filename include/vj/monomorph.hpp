/**
 * @file monomorph.h
 * @brief Generic Monomorphization for VJ Language
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 * 
 * This module implements compile-time specialization (monomorphization) of
 * generic functions and structs. When a generic function like `identity<T>`
 * is called with a concrete type like `int`, we generate a specialized
 * version `identity$int` with all type parameters replaced.
 * 
 * Key features:
 * - Function specialization with type substitution
 * - Struct layout specialization
 * - Deduplication of identical instantiations
 * - Name mangling for unique specializations
 */

#ifndef VJ_MONOMORPH_HPP
#define VJ_MONOMORPH_HPP

#include "vj/type.hpp"
#include "vj/ir.hpp"
#include "ast.hpp"
#include "vj/symbol_table.hpp"
#include "vj/arena.hpp"
#include <stdbool.h>
#include <stddef.h>

// ============================================================================
// Forward Declarations
// ============================================================================

struct MonomorphContext;
struct MonomorphEntry;
struct MonomorphStats;

// ============================================================================
// Specialization Cache Entry
// ============================================================================

/**
 * @brief Entry in the monomorphization cache
 * Maps (generic_name, type_args) -> specialized IR function/type
 */
struct MonomorphEntry {
    const char* generic_name;       // Original generic function/struct name
    size_t generic_name_length;
    
    Type** type_args;               // Concrete type arguments
    size_t arg_count;
    
    char* mangled_name;             // Generated specialized name
    
    // For function specializations
    IRFunction* specialized_func;
    
    // For struct specializations  
    IRType* specialized_struct;
    Type* specialized_type;         // Semantic type (from type_instantiate)
    
    // Hash chain
    MonomorphEntry* next;
};

// ============================================================================
// Monomorphization Statistics
// ============================================================================

/**
 * @brief Statistics about monomorphization
 */
struct MonomorphStats {
    size_t functions_specialized;   // Number of function specializations
    size_t structs_specialized;     // Number of struct specializations
    size_t cache_hits;              // Reused existing specializations
    size_t cache_misses;            // Created new specializations
    size_t deduplications;          // Identical specializations merged
};

struct MonomorphPendingQueue {
    ASTDecl** decls;
    Type*** type_args;
    size_t* arg_counts;
    size_t count;
    size_t capacity;
};

// ============================================================================
// Monomorphization Context
// ============================================================================

/**
 * @brief Main context for monomorphization pass
 */
struct MonomorphContext {
    // Memory management
    Arena* arena;
    
    // Type context for type operations
    TypeContext* types;
    
    // Symbol table for lookups
    SymbolTable* symbols;
    
    // Target IR module
    IRModule* module;
    
    // Specialization cache (hash table)
    MonomorphEntry** buckets;
    size_t bucket_count;
    size_t entry_count;
    
    // Pending specializations (work queue)
    MonomorphPendingQueue pending;
    
    // Statistics
    MonomorphStats stats;
    
    // Error handling
    bool has_error;
    char error_message[256];
};

// ============================================================================
// Context Management
// ============================================================================

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Create a monomorphization context
 * @param arena Memory arena for allocations
 * @param types Type context for type operations
 * @param symbols Symbol table for lookups
 * @param module Target IR module
 * @return New monomorph context or NULL on failure
 */
MonomorphContext* monomorph_context_create(Arena* arena, TypeContext* types,
                                            SymbolTable* symbols, IRModule* module);

/**
 * @brief Destroy a monomorphization context
 * @param ctx Context to destroy
 */
void monomorph_context_destroy(MonomorphContext* ctx);

/**
 * @brief Reset context for reuse
 * @param ctx Context to reset
 */
void monomorph_context_reset(MonomorphContext* ctx);

// ============================================================================
// Name Mangling
// ============================================================================

/**
 * @brief Generate a mangled name for a specialization
 * @param ctx Context
 * @param base_name Original generic name
 * @param type_args Type arguments
 * @param arg_count Number of type arguments
 * @return Mangled name (allocated in arena)
 * 
 * Examples:
 *   identity<int>      -> identity$int$
 *   Pair<int, string>  -> Pair$int$string$
 *   Box<List<int>>     -> Box$List$int$$
 */
char* monomorph_mangle_name(MonomorphContext* ctx, const char* base_name,
                            Type** type_args, size_t arg_count);

/**
 * @brief Append type name to buffer for mangling
 * @param ctx Context
 * @param type Type to mangle
 * @param buffer Output buffer
 * @param buf_size Buffer size
 * @param offset Current offset (updated)
 */
void monomorph_mangle_type(MonomorphContext* ctx, Type* type,
                           char* buffer, size_t buf_size, size_t* offset);

// ============================================================================
// Function Specialization
// ============================================================================

/**
 * @brief Get or create a specialized function
 * @param ctx Monomorph context
 * @param generic_decl AST declaration of generic function
 * @param type_args Concrete type arguments
 * @param arg_count Number of type arguments
 * @return Specialized IR function or NULL on error
 * 
 * This is the main entry point for function specialization.
 * First checks the cache, then creates a new specialization if needed.
 */
IRFunction* monomorph_get_or_create_function(MonomorphContext* ctx,
                                              ASTDecl* generic_decl,
                                              Type** type_args, size_t arg_count);

/**
 * @brief Create a specialized function (internal)
 * @param ctx Monomorph context
 * @param generic_decl AST declaration of generic function
 * @param type_args Concrete type arguments
 * @param arg_count Number of type arguments
 * @param mangled_name Pre-computed mangled name
 * @return Specialized IR function or NULL on error
 */
IRFunction* monomorph_specialize_function(MonomorphContext* ctx,
                                           ASTDecl* generic_decl,
                                           Type** type_args, size_t arg_count,
                                           const char* mangled_name);

/**
 * @brief Queue a function for deferred specialization
 * @param ctx Monomorph context
 * @param decl Generic function declaration
 * @param type_args Type arguments
 * @param arg_count Number of arguments
 * @return true on success
 */
bool monomorph_queue_function(MonomorphContext* ctx, ASTDecl* decl,
                               Type** type_args, size_t arg_count);

/**
 * @brief Process all pending specializations
 * @param ctx Monomorph context
 * @return true if all succeeded
 */
bool monomorph_process_pending(MonomorphContext* ctx);

// ============================================================================
// Struct Specialization
// ============================================================================

/**
 * @brief Get or create a specialized struct type
 * @param ctx Monomorph context
 * @param generic_type Generic struct Type
 * @param type_args Concrete type arguments
 * @param arg_count Number of type arguments
 * @return Specialized IR type or NULL on error
 */
IRType* monomorph_get_or_create_struct(MonomorphContext* ctx,
                                        Type* generic_type,
                                        Type** type_args, size_t arg_count);

/**
 * @brief Create specialized struct layout (internal)
 * @param ctx Monomorph context
 * @param instantiated_type Already-instantiated semantic Type
 * @return Specialized IR type or NULL on error
 */
IRType* monomorph_specialize_struct(MonomorphContext* ctx, Type* instantiated_type);

// ============================================================================
// Cache Operations
// ============================================================================

/**
 * @brief Look up a specialization in the cache
 * @param ctx Monomorph context
 * @param generic_name Original name
 * @param type_args Type arguments
 * @param arg_count Number of arguments
 * @return Cache entry or NULL if not found
 */
MonomorphEntry* monomorph_cache_lookup(MonomorphContext* ctx,
                                        const char* generic_name,
                                        Type** type_args, size_t arg_count);

/**
 * @brief Insert a specialization into the cache
 * @param ctx Monomorph context
 * @param entry Entry to insert
 * @return true on success
 */
bool monomorph_cache_insert(MonomorphContext* ctx, MonomorphEntry* entry);

/**
 * @brief Compute hash for cache lookup
 * @param generic_name Generic name
 * @param type_args Type arguments
 * @param arg_count Number of arguments
 * @return Hash value
 */
uint32_t monomorph_cache_hash(const char* generic_name,
                               Type** type_args, size_t arg_count);

// ============================================================================
// Type Conversion
// ============================================================================

/**
 * @brief Convert semantic Type to IR Type
 * @param ctx Monomorph context
 * @param type Semantic type (must be concrete, no TYPE_VAR)
 * @return IR type or NULL on error
 */
IRType* monomorph_type_to_ir(MonomorphContext* ctx, Type* type);

// ============================================================================
// Type Argument Resolution
// ============================================================================

/**
 * @brief Resolve explicit type arguments from AST
 * @param ctx Monomorph context
 * @param call_expr Call expression with type arguments
 * @param out_types Output: resolved types
 * @param out_count Output: number of types
 * @return true on success
 */
bool monomorph_resolve_type_args(MonomorphContext* ctx, ASTExpr* call_expr,
                                  Type*** out_types, size_t* out_count);

/**
 * @brief Infer type arguments from argument types
 * @param ctx Monomorph context
 * @param generic_decl Generic function declaration
 * @param arg_types Types of actual arguments
 * @param arg_count Number of arguments
 * @param out_types Output: inferred types
 * @param out_count Output: number of types
 * @return true on success
 */
bool monomorph_infer_type_args(MonomorphContext* ctx, ASTDecl* generic_decl,
                                Type** arg_types, size_t arg_count,
                                Type*** out_types, size_t* out_count);

// ============================================================================
// Statistics & Debugging
// ============================================================================

/**
 * @brief Get monomorphization statistics
 * @param ctx Monomorph context
 * @return Statistics struct
 */
MonomorphStats monomorph_get_stats(MonomorphContext* ctx);

/**
 * @brief Print monomorphization statistics
 * @param ctx Monomorph context
 */
void monomorph_print_stats(MonomorphContext* ctx);

/**
 * @brief Print all cached specializations
 * @param ctx Monomorph context
 */
void monomorph_print_cache(MonomorphContext* ctx);

// ============================================================================
// Error Handling
// ============================================================================

/**
 * @brief Check if context has an error
 * @param ctx Monomorph context
 * @return true if error occurred
 */
bool monomorph_has_error(MonomorphContext* ctx);

/**
 * @brief Get error message
 * @param ctx Monomorph context
 * @return Error message or NULL
 */
const char* monomorph_get_error(MonomorphContext* ctx);

#ifdef __cplusplus
}
#endif

#endif // VJ_MONOMORPH_H

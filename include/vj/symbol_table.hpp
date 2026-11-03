/**
 * @file symbol_table.h
 * @brief Symbol Table for vjlanguage
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 *
 * Symbol table provides scoped symbol management for semantic analysis.
 * Works with scope.h for scope resolution and resolver.h for name resolution.
 */

#ifndef VJ_SYMBOL_TABLE_HPP
#define VJ_SYMBOL_TABLE_HPP

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include "vj/hashtable.hpp"
#include "vj/scope.hpp"  // Scope types and SourceLocation
#include "vj/ast.hpp"    // For Visibility enum
#include "vj/function_effect.hpp"
#include "vj/read_only_declarations.hpp"

// ============================================================================
// Symbol Kinds
// ============================================================================

// Symbol kinds - what kind of entity the symbol represents
enum SymbolKind {
    SYMBOL_VARIABLE,      // Local or global variable
    SYMBOL_CONSTANT,      // Constant value (const)
    SYMBOL_FUNCTION,      // Function definition
    SYMBOL_PARAMETER,     // Function parameter
    SYMBOL_TYPE,          // Type definition (struct, enum, type alias)
    SYMBOL_TYPE_PARAM,    // Generic type parameter (T, U, etc.)
    SYMBOL_STRUCT,        // Struct definition
    SYMBOL_ENUM,          // Enum definition
    SYMBOL_ENUM_MEMBER,   // Enum member
    SYMBOL_INTERFACE,     // Interface definition
    SYMBOL_TYPE_ALIAS,    // Type alias definition
    SYMBOL_MODULE,        // Module/namespace
};

// Symbol flags for additional properties
enum SymbolFlags {
    SYMBOL_FLAG_NONE       = 0,
    SYMBOL_FLAG_MUTABLE    = 1 << 0,   // Mutable variable (let mut)
    SYMBOL_FLAG_EXPORTED   = 1 << 1,   // Exported from module
    SYMBOL_FLAG_IMPORTED   = 1 << 2,   // Imported from another module
    SYMBOL_FLAG_BUILTIN    = 1 << 3,   // Built-in symbol
    SYMBOL_FLAG_INITIALIZED= 1 << 4,   // Has been initialized
    SYMBOL_FLAG_GENERIC    = 1 << 6,   // Generic/parameterized type
    SYMBOL_FLAG_ASYNC      = 1 << 7,   // async function (may use await)
    SYMBOL_FLAG_WORKFLOW_MAP_RESULT = 1 << 8, // Result binding produced by workflow map
    SYMBOL_FLAG_PACKAGE_INDEXED = 1 << 9, // Bound from the package declaration interface
    SYMBOL_FLAG_COMPILER_PRIVATE = 1 << 10, // Compiler-owned intrinsic; never source-owned by name
};

// Note: SourceLocation, ScopeType, and Scope are defined in scope.h
// Visibility is defined in ast.hpp

// Forward declarations
struct Type;  // Type information (defined elsewhere)
struct VJModule;  // Module payload (defined in module.hpp)

// Symbol entry representing a named entity
struct Symbol {
    const char* name;           // Symbol name (owned, duplicated)
    SymbolKind kind;            // Kind of symbol
    uint32_t flags;             // Symbol flags (SymbolFlags)
    VJFunctionEffectMask function_effects; // Explicit function-effect metadata
    uint32_t compiler_host_identity; // Published only by compiler builtin registration
    SourceLocation location;    // Where the symbol was defined
    struct Type* type;          // Type information (nullable)
    void* data;                 // Kind-specific data (nullable)
    VJModule* definition_owner; // Borrowed defining module; owned by the compilation session
    VJModule* module;           // Typed module payload for SYMBOL_MODULE entries
    const char* link_name;      // Canonical imported/exported linkage name

    // Typed enum-member metadata. `data` remains available for general symbol
    // payloads, but enum lowering must not recover declarations from integers
    // hidden in an untyped pointer.
    ASTEnumDecl* enum_decl;
    ASTEnumVariant* enum_variant;
    size_t enum_discriminant;
    ASTInterfaceDecl* interface_decl;  // Typed interface declaration payload
    ASTDecl* declaration;               // Typed complete AST declaration payload
    Scope* namespace_scope; // Borrowed child owned by this symbol table.
    ASTModuleDecl* module_decl;         // Typed nested module declaration payload
    
    // Visibility control
    Visibility visibility;      // Visibility level (from ast.hpp)
    const char* visibility_path; // For pub(in path), NULL otherwise
    const char* module_path;    // Module this symbol belongs to
    
    // For debugging and error messages
    // Borrowed from the owning symbol table; never serialized or copied across tables.
    Scope* declaring_scope;
    uint32_t scope_depth;       // Nesting depth where defined
    uint32_t index;             // Index within scope (for locals)
    struct Symbol* overload_next; // Same-scope function overload chain
    uint32_t overload_index;       // Declaration ordinal within the overload set
};

// Symbol table manages all scopes and symbols
struct SymbolTable {
    Scope* global_scope;        // Root global scope
    Scope* current_scope;       // Current active scope
    uint32_t scope_count;       // Total number of scopes
    uint32_t symbol_count;      // Total number of symbols
    // Borrowed from the checking source owner; mutable lookup never follows it.
    const vj::semantic::ReadOnlyDeclarations* accepted_declarations;
};

// ============================================================================
// Symbol Table Creation/Destruction
// ============================================================================

// Create a new symbol table with global scope
SymbolTable* symbol_table_create(void);

/** Create an isolated compiler snapshot sharing only immutable type/data payloads. */
SymbolTable* symbol_table_clone_for_worker(const SymbolTable* source);

// Destroy symbol table and free all resources
void symbol_table_destroy(SymbolTable* table);

// ============================================================================
// Scope Management
// ============================================================================

// Enter a new scope (pushes onto scope stack)
Scope* symbol_table_enter_scope(SymbolTable* table, ScopeType type, const char* name);

// Exit current scope (pops from scope stack)
void symbol_table_exit_scope(SymbolTable* table);

// Get the current scope
Scope* symbol_table_current_scope(const SymbolTable* table);

// Get the global scope
Scope* symbol_table_global_scope(const SymbolTable* table);

// Get scope depth
uint32_t symbol_table_depth(const SymbolTable* table);

// Find enclosing scope of a specific type
Scope* symbol_table_find_enclosing_scope(const SymbolTable* table, ScopeType type);

// ============================================================================
// Symbol Operations
// ============================================================================

// Define a new symbol in the current scope
// Returns NULL if symbol already exists in current scope
Symbol* symbol_table_define(SymbolTable* table, 
                           const char* name,
                           SymbolKind kind,
                           uint32_t flags,
                           SourceLocation location);

// Define a symbol in a specific scope
Symbol* symbol_table_define_in_scope(Scope* scope,
                                     const char* name,
                                     SymbolKind kind,
                                     uint32_t flags,
                                     SourceLocation location);
/** Add a same-name function overload to the existing function symbol. */
Symbol* symbol_table_define_overload(SymbolTable* table, const char* name,
                                     uint32_t flags, SourceLocation location);
/** Return the next declaration in a function overload set. */
const Symbol* symbol_table_overload_next(const Symbol* symbol);
// Check one declaration from the current lexical scope, including overload members.
bool symbol_table_symbol_visible(const SymbolTable* table, const Symbol* symbol);

// Read through a const table without lending a mutable declaration. Mutable
// access requires the owning compiler's mutable table; Type/AST payloads are
// not transitively const and require their separate ownership contracts.
// Look up a symbol by name (searches current scope and all parent scopes)
const Symbol* symbol_table_lookup(const SymbolTable* table, const char* name);
Symbol* symbol_table_lookup(SymbolTable* table, const char* name);

// Look up a symbol only in the current scope (no parent search)
const Symbol* symbol_table_lookup_local(const SymbolTable* table, const char* name);
Symbol* symbol_table_lookup_local(SymbolTable* table, const char* name);

// Look up a symbol in a specific scope only
const Symbol* symbol_table_lookup_in_scope(const Scope* scope, const char* name);
Symbol* symbol_table_lookup_in_scope(Scope* scope, const char* name);

// Check if a symbol exists in the current scope
bool symbol_table_has_local(const SymbolTable* table, const char* name);

// Check if a symbol exists anywhere in the scope chain
bool symbol_table_has(const SymbolTable* table, const char* name);

// ============================================================================
// Symbol Properties
// ============================================================================

// Set symbol type
void symbol_set_type(Symbol* symbol, struct Type* type);

// Replace builtin provenance before a source declaration or import takes ownership.
namespace vj::semantic {
void symbol_rebind_builtin(Symbol* symbol, SymbolKind kind, uint32_t flags,
                           SourceLocation location);
}

// Set symbol data
void symbol_set_data(Symbol* symbol, void* data);

// Add flags to symbol
void symbol_add_flags(Symbol* symbol, uint32_t flags);

// Remove flags from symbol
void symbol_remove_flags(Symbol* symbol, uint32_t flags);

// Check if symbol has specific flags
bool symbol_has_flags(const Symbol* symbol, uint32_t flags);

// Mark symbol as initialized  
void symbol_mark_initialized(Symbol* symbol);

// Set symbol visibility
void symbol_set_visibility(Symbol* symbol, Visibility level, 
                          const char* visibility_path, const char* module_path);

// ============================================================================
// Iteration
// ============================================================================

// Callback for iterating over symbols
using SymbolIterator = void(Symbol* symbol, void* userdata);

// Iterate over all symbols in a scope
void scope_foreach(const Scope* scope, SymbolIterator* iter, void* userdata);

// Iterate over all symbols in current scope and parents
void symbol_table_foreach(const SymbolTable* table, SymbolIterator* iter, void* userdata);

// ============================================================================
// Utilities
// ============================================================================

// Get string representation of symbol kind
const char* symbol_kind_to_string(SymbolKind kind);

// Get string representation of scope type
const char* scope_type_to_string(ScopeType type);

// Get number of symbols in a scope
size_t scope_symbol_count(const Scope* scope);

// Print symbol table for debugging
void symbol_table_dump(const SymbolTable* table);

// Create a source location
SourceLocation source_location_create(const char* filename, 
                                       uint32_t line, 
                                       uint32_t column,
                                       uint32_t offset);

#endif // VJ_SYMBOL_TABLE_H

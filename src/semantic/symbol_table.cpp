/**
 * @file symbol_table.c
 * @brief Symbol Table Implementation
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 *
 * Works with scope.c for scope resolution and resolver.c for name resolution.
 */

#include <string>
#include <cstdint>
#include "../utils/vj_alloc.hpp"
#include "vj/ast.hpp"
#include "vj/hashtable.hpp"
#include "vj/utils/hashtable.hpp"
#include "vj/symbol_table.hpp"
#include "vj/scope.hpp"
#include "vj/symbol_table_impl.hpp"
#include "vj/semantic/symbol_table_enum_impl.hpp"

using enum Visibility;

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <assert.h>

namespace vj::semantic {

#define SCOPE_INITIAL_CAPACITY 16


// ============================================================================
// Internal Helper Functions
// ============================================================================

// Note: scope_create and scope_destroy are now in scope.c

static Symbol* symbol_create(const char* name, SymbolKind kind, uint32_t flags,
                             SourceLocation location, uint32_t scope_depth, uint32_t index) {
    Symbol* symbol = (Symbol*)vj_heap_alloc(sizeof(Symbol));
    if (!symbol) {
        return nullptr;
    }

    // Portable alternative to strndup (not available on all platforms)
    // Copy the name up to a reasonable length
    size_t const max_len = 256;  // Reasonable max identifier length
    size_t const actual_len = name ? strnlen(name, max_len) : 0;
    char* name_copy = (char*)vj_heap_alloc(actual_len + 1);
    if (!name_copy) {
        vj_heap_free(symbol);
        return nullptr;
    }
    if (actual_len > 0) {
        memcpy(name_copy, name, actual_len);
    }
    name_copy[actual_len] = '\0';
    symbol->name = name_copy;

    symbol->kind = kind;
    symbol->flags = flags;
    symbol->function_effects = VJ_FUNCTION_EFFECT_UNKNOWN;
    symbol->compiler_host_identity = 0;
    symbol->location = location;
    symbol->type = nullptr;
    symbol->data = nullptr;
    symbol->definition_owner = nullptr;
    symbol->module = nullptr;
    symbol->link_name = nullptr;
    symbol->enum_decl = nullptr;
    symbol->enum_variant = nullptr;
    symbol->enum_discriminant = 0;
    symbol->interface_decl = nullptr;
    symbol->declaration = nullptr;
    symbol->module_decl = nullptr;
    symbol->namespace_scope = nullptr;
    symbol->declaring_scope = nullptr;
    symbol->scope_depth = scope_depth;
    symbol->index = index;
    symbol->overload_next = nullptr;
    symbol->overload_index = 0;

    // Initialize visibility fields (default to private)
    symbol->visibility = VISIBILITY_PRIVATE;
    symbol->visibility_path = nullptr;
    symbol->module_path = nullptr;

    return symbol;
}

// ============================================================================
// Symbol Table Creation/Destruction
// ============================================================================

SymbolTable* symbol_table_create(void) {
    SymbolTable* table = (SymbolTable*)vj_heap_alloc(sizeof(SymbolTable));
    if (!table) {
        return nullptr;
    }

    table->global_scope = scope_create(SCOPE_GLOBAL, nullptr, nullptr);
    if (!table->global_scope) {
        vj_heap_free(table);
        return nullptr;
    }

    table->current_scope = table->global_scope;
    table->scope_count = 1;
    table->symbol_count = 0;
    table->accepted_declarations = nullptr;

    return table;
}

struct SymbolTableCloneContext {
    Scope* destination;
    bool failed = false;
};

static void clone_scope_symbol(Symbol* source, SymbolTableCloneContext& context) {
    if (!source || !context.destination) {
        return;
    }
    Symbol* copy = vj::semantic::symbol_table_define_in_scope(
        context.destination, source->name, source->kind, source->flags, source->location);
    if (!copy) {
        context.failed = true;
        return;
    }
    auto copy_attributes = [](Symbol* target, const Symbol* original) {
        target->compiler_host_identity = original->compiler_host_identity;
        target->type = original->type;
        target->data = original->data;
        target->definition_owner = original->definition_owner;
        target->module = original->module;
        target->link_name = original->link_name;
        target->enum_decl = original->enum_decl;
        target->enum_variant = original->enum_variant;
    target->enum_discriminant = original->enum_discriminant;
    target->interface_decl = original->interface_decl;
    target->declaration = original->declaration;
    target->module_decl = original->module_decl;
        target->visibility = original->visibility;
        target->visibility_path = original->visibility_path;
        target->module_path = original->module_path;
        target->scope_depth = original->scope_depth;
        target->index = original->index;
    };
    copy_attributes(copy, source);
    Symbol* source_overload = source->overload_next;
    Symbol* copy_tail = copy;
    while (source_overload) {
        Symbol* overload = symbol_create(source_overload->name, source_overload->kind,
                                         source_overload->flags, source_overload->location,
                                         source_overload->scope_depth, source_overload->index);
        if (!overload) { context.failed = true; return; }
        overload->declaring_scope = context.destination;
        copy_attributes(overload, source_overload);
        overload->overload_index = source_overload->overload_index;
        copy_tail->overload_next = overload;
        copy_tail = overload;
        source_overload = source_overload->overload_next;
    }
}

static bool clone_scope_tree(const Scope* source, Scope* destination, uint32_t* scope_count) {
    if (!source || !destination) return false;
    SymbolTableCloneContext context{destination};
    scope_foreach(source, [&context](Symbol* symbol) {
        clone_scope_symbol(symbol, context);
    });
    if (context.failed) return false;
    for (const Scope* child = source->children; child; child = child->next_sibling) {
        Scope* child_copy = scope_create(child->type, child->name, destination);
        if (!child_copy) return false;
        child_copy->location = child->location;
        if (scope_count) {
            ++(*scope_count);
        }
        if (!clone_scope_tree(child, child_copy, scope_count)) return false;
        scope_foreach(source, [&](Symbol* original) {
            if (original->namespace_scope == child) {
                auto* copied = vj::semantic::symbol_table_lookup_in_scope(destination, original->name);
                if (copied) copied->namespace_scope = child_copy;
            }
        });
    }
    return true;
}

SymbolTable* symbol_table_clone_for_worker(const SymbolTable* source) {
    if (!source || !source->global_scope) {
        return nullptr;
    }
    SymbolTable* clone = symbol_table_create();
    if (!clone) {
        return nullptr;
    }
    if (!clone_scope_tree(source->global_scope, clone->global_scope, &clone->scope_count)) {
        vj::semantic::symbol_table_destroy(clone);
        return nullptr;
    }
    clone->current_scope = clone->global_scope;
    clone->symbol_count = source->symbol_count;
    return clone;
}

void symbol_table_destroy(SymbolTable* table) {
    if (!table) {
        return;
    }

    scope_destroy(table->global_scope);
    vj_heap_free(table);
}

// ============================================================================
// Scope Management
// ============================================================================

Scope* symbol_table_enter_scope(SymbolTable* table, ScopeType type, const char* name) {
    assert(table != nullptr);

    Scope* new_scope = scope_create(type, name, table->current_scope);
    if (!new_scope) {
        return nullptr;
    }

    table->current_scope = new_scope;
    table->scope_count++;

    return new_scope;
}

void symbol_table_exit_scope(SymbolTable* table) {
    assert(table != nullptr);
    assert(table->current_scope != nullptr);
    assert(table->current_scope->parent != nullptr && "Cannot exit global scope");

    table->current_scope = table->current_scope->parent;
}

Scope* symbol_table_current_scope(const SymbolTable* table) {
    assert(table != nullptr);
    return table->current_scope;
}

Scope* symbol_table_global_scope(const SymbolTable* table) {
    assert(table != nullptr);
    return table->global_scope;
}

uint32_t symbol_table_depth(const SymbolTable* table) {
    assert(table != nullptr);
    return table->current_scope ? table->current_scope->depth : 0;
}

Scope* symbol_table_find_enclosing_scope(const SymbolTable* table, ScopeType type) {
    assert(table != nullptr);

    Scope* scope = table->current_scope;
    while (scope) {
        if (scope->type == type) {
            return scope;
        }
        scope = scope->parent;
    }

    return nullptr;
}

// ============================================================================
// Symbol Operations
// ============================================================================

Symbol* symbol_table_define(SymbolTable* table, const char* name, SymbolKind kind, uint32_t flags,
                            SourceLocation location) {
    assert(table != nullptr);
    assert(name != nullptr);

    return vj::semantic::symbol_table_define_in_scope(table->current_scope, name, kind, flags, location);
}

Symbol* symbol_table_define_in_scope(Scope* scope, const char* name, SymbolKind kind,
                                     uint32_t flags, SourceLocation location) {
    assert(scope != nullptr);
    assert(name != nullptr);

    // Check if symbol already exists in this scope
    if (hashtable_has(scope->symbols, name)) {
        return nullptr;  // Symbol already defined
    }

    // Create the symbol
    uint32_t const index = scope->local_count;
    Symbol* symbol = symbol_create(name, kind, flags, location, scope->depth, index);
    if (!symbol) {
        return nullptr;
    }

    symbol->declaring_scope = scope;

    // Add to scope
    if (!hashtable_set(scope->symbols, name, symbol)) {
        vj_heap_free((void*)symbol->name);
        vj_heap_free(symbol);
        return nullptr;
    }

    // Increment local count for variables and parameters
    if (kind == SYMBOL_VARIABLE || kind == SYMBOL_PARAMETER) {
        scope->local_count++;
    }

    return symbol;
}

Symbol* symbol_table_define_overload(SymbolTable* table, const char* name,
                                     uint32_t flags, SourceLocation location) {
    if (!table || !name) return nullptr;
    Symbol* first = vj::semantic::symbol_table_lookup_local(table, name);
    if (!first || first->kind != SYMBOL_FUNCTION) return nullptr;
    Symbol* overload = symbol_create(name, SYMBOL_FUNCTION, flags, location,
                                      first->scope_depth, first->index);
    if (!overload) return nullptr;
    overload->declaring_scope = first->declaring_scope;
    Symbol* tail = first;
    while (tail->overload_next) tail = tail->overload_next;
    overload->overload_index = tail->overload_index + 1;
    tail->overload_next = overload;
    table->symbol_count++;
    return overload;
}

const Symbol* symbol_table_overload_next(const Symbol* symbol) {
    return symbol ? symbol->overload_next : nullptr;
}

bool symbol_table_symbol_visible(const SymbolTable* table, const Symbol* symbol) {
    if (!table || !symbol) return false;
    if (symbol->visibility != VISIBILITY_PRIVATE) return true;
    for (auto* scope = table->current_scope; scope; scope = scope->parent)
        if (scope == symbol->declaring_scope) return true;
    return table->accepted_declarations &&
        table->accepted_declarations->permits_private_global(symbol);
}

static Symbol* lookup_symbol(const SymbolTable* table, const char* name) {
    assert(table != nullptr);
    assert(name != nullptr);

    Scope const* scope = table->current_scope;
    while (scope) {
        Symbol* symbol = (Symbol*)hashtable_get(scope->symbols, name);
        if (symbol) {
            return symbol;
        }
        scope = scope->parent;
    }

    const char* separator = strstr(name, "::");
    if (!separator || separator == name) return nullptr;
    const std::string prefix(name, static_cast<size_t>(separator - name));
    Symbol* owner = lookup_symbol(table, prefix.c_str());
    if (!owner || owner->kind != SYMBOL_MODULE || !owner->namespace_scope) return nullptr;
    const auto visible = [&](const Symbol* symbol) {
        return vj::semantic::symbol_table_symbol_visible(table, symbol);
    };
    const auto visible_terminal = [&](Symbol* symbol) -> Symbol* {
        for (auto* candidate = symbol; candidate; candidate = candidate->overload_next)
            if (visible(candidate)) return candidate;
        return nullptr;
    };
    if (!visible(owner)) return nullptr;
    const char* remainder = separator + 2;
    Scope* owned_scope = owner->namespace_scope;
    while ((separator = strstr(remainder, "::")) != nullptr) {
        if (auto* terminal = vj::semantic::symbol_table_lookup_in_scope(owned_scope, remainder))
            return visible_terminal(terminal);
        const std::string segment(remainder, static_cast<size_t>(separator - remainder));
        auto* nested = vj::semantic::symbol_table_lookup_in_scope(owned_scope, segment.c_str());
        if (!nested || nested->kind != SYMBOL_MODULE || !nested->namespace_scope || !visible(nested)) return nullptr;
        owned_scope = nested->namespace_scope;
        remainder = separator + 2;
    }
    auto* terminal = vj::semantic::symbol_table_lookup_in_scope(owned_scope, remainder);
    return visible_terminal(terminal);
}

const Symbol* symbol_table_lookup(const SymbolTable* table, const char* name) {
    if (const auto* local = lookup_symbol(table, name)) return local;
    return table->accepted_declarations ? table->accepted_declarations->lookup(name) : nullptr;
}

Symbol* symbol_table_lookup(SymbolTable* table, const char* name) {
    return lookup_symbol(table, name);
}

const Symbol* symbol_table_lookup_local(const SymbolTable* table, const char* name) {
    assert(table != nullptr);
    assert(name != nullptr);
    return vj::semantic::symbol_table_lookup_in_scope(static_cast<const Scope*>(table->current_scope), name);
}

Symbol* symbol_table_lookup_local(SymbolTable* table, const char* name) {
    assert(table != nullptr);
    assert(name != nullptr);

    return vj::semantic::symbol_table_lookup_in_scope(table->current_scope, name);
}

const Symbol* symbol_table_lookup_in_scope(const Scope* scope, const char* name) {
    assert(scope != nullptr);
    assert(name != nullptr);
    return static_cast<const Symbol*>(hashtable_get(scope->symbols, name));
}

Symbol* symbol_table_lookup_in_scope(Scope* scope, const char* name) {
    assert(scope != nullptr);
    assert(name != nullptr);

    return (Symbol*)hashtable_get(scope->symbols, name);
}

bool symbol_table_has_local(const SymbolTable* table, const char* name) {
    assert(table != nullptr);
    assert(name != nullptr);

    return hashtable_has(table->current_scope->symbols, name);
}

bool symbol_table_has(const SymbolTable* table, const char* name) {
    return vj::semantic::symbol_table_lookup(table, name) != nullptr;
}

// ============================================================================
// Symbol Properties
// ============================================================================

void symbol_rebind_builtin(Symbol* symbol, SymbolKind kind, uint32_t flags,
                           SourceLocation location) {
    assert(symbol != nullptr);
    assert(symbol->flags & SYMBOL_FLAG_BUILTIN);
    // Names, scope coordinates and overload storage belong to the table. All
    // declaration payload and linkage provenance belong to the replaced owner.
    symbol->kind = kind;
    symbol->flags = flags & ~SYMBOL_FLAG_BUILTIN;
    symbol->location = location;
    symbol->function_effects = VJ_FUNCTION_EFFECT_UNKNOWN;
    symbol->compiler_host_identity = 0;
    symbol->type = nullptr;
    symbol->data = nullptr;
    symbol->definition_owner = nullptr;
    symbol->module = nullptr;
    symbol->link_name = nullptr;
    symbol->enum_decl = nullptr;
    symbol->enum_variant = nullptr;
    symbol->enum_discriminant = 0;
    symbol->interface_decl = nullptr;
    symbol->declaration = nullptr;
    symbol->module_decl = nullptr;
    symbol->namespace_scope = nullptr;
    symbol->visibility = VISIBILITY_PRIVATE;
    symbol->visibility_path = nullptr;
    symbol->module_path = nullptr;
}

void symbol_set_type(Symbol* symbol, struct Type* type) {
    assert(symbol != nullptr);
    symbol->type = type;
}

void symbol_set_enum_decl(Symbol* symbol, ASTEnumDecl* declaration) {
    assert(symbol != nullptr);
    symbol->enum_decl = declaration;
}

ASTEnumDecl* symbol_enum_decl(const Symbol* symbol) {
    return symbol ? symbol->enum_decl : nullptr;
}

void symbol_set_data(Symbol* symbol, void* data) {
    assert(symbol != nullptr);
    symbol->data = data;
}

void symbol_add_flags(Symbol* symbol, uint32_t flags) {
    assert(symbol != nullptr);
    symbol->flags |= flags;
}

void symbol_remove_flags(Symbol* symbol, uint32_t flags) {
    assert(symbol != nullptr);
    symbol->flags &= ~flags;
}

bool symbol_has_flags(const Symbol* symbol, uint32_t flags) {
    assert(symbol != nullptr);
    return (symbol->flags & flags) == flags;
}

void symbol_mark_initialized(Symbol* symbol) {
    vj::semantic::symbol_add_flags(symbol, SYMBOL_FLAG_INITIALIZED);
}

void symbol_set_visibility(Symbol* symbol, Visibility level, const char* visibility_path,
                           const char* module_path) {
    if (!symbol) {
        return;
    }

    symbol->visibility = level;
    symbol->visibility_path = visibility_path;
    symbol->module_path = module_path;
}

// ============================================================================
// Iteration
// ============================================================================

void scope_foreach(const Scope* scope, const SymbolVisitor& visitor) {
    assert(scope != nullptr);
    assert(visitor);

    vj::utils::hashtable_foreach_impl(scope->symbols, [&visitor](const char*, void* value) {
        visitor(static_cast<Symbol*>(value));
    });
}

void symbol_table_foreach(const SymbolTable* table, const SymbolVisitor& visitor) {
    assert(table != nullptr);
    assert(visitor);

    Scope const* scope = table->current_scope;
    while (scope) {
        vj::semantic::scope_foreach(scope, visitor);
        scope = scope->parent;
    }
}

// ============================================================================
// Utilities
// ============================================================================

const char* symbol_kind_to_string(SymbolKind kind) {
    switch (kind) {
        case SYMBOL_VARIABLE:
            return "variable";
        case SYMBOL_CONSTANT:
            return "constant";
        case SYMBOL_FUNCTION:
            return "function";
        case SYMBOL_PARAMETER:
            return "parameter";
        case SYMBOL_TYPE:
            return "type";
        case SYMBOL_STRUCT:
            return "struct";
        case SYMBOL_ENUM:
            return "enum";
        case SYMBOL_ENUM_MEMBER:
            return "enum_member";
        case SYMBOL_INTERFACE:
            return "interface";
        case SYMBOL_MODULE:
            return "module";
        default:
            return "unknown";
    }
}

const char* scope_type_to_string(ScopeType type) {
    switch (type) {
        case SCOPE_GLOBAL:
            return "global";
        case SCOPE_FUNCTION:
            return "function";
        case SCOPE_BLOCK:
            return "block";
        case SCOPE_STRUCT:
            return "struct";
        case SCOPE_ENUM:
            return "enum";
        case SCOPE_INTERFACE:
            return "interface";
        default:
            return "unknown";
    }
}

size_t scope_symbol_count(const Scope* scope) {
    assert(scope != nullptr);
    return hashtable_size(scope->symbols);
}

static void dump_symbol(const Symbol* symbol, int indent) {

    for (int i = 0; i < indent; i++) {
        printf("  ");
    }
    printf("  - %s: %s", symbol->name, vj::semantic::symbol_kind_to_string(symbol->kind));

    if (symbol->flags & SYMBOL_FLAG_MUTABLE) {
        printf(" [mut]");
    }
    if (symbol->flags & SYMBOL_FLAG_EXPORTED) {
        printf(" [export]");
    }
    if (symbol->flags & SYMBOL_FLAG_IMPORTED) {
        printf(" [import]");
    }
    if (symbol->flags & SYMBOL_FLAG_BUILTIN) {
        printf(" [builtin]");
    }
    if (symbol->flags & SYMBOL_FLAG_INITIALIZED) {
        printf(" [init]");
    }
    if (symbol->location.filename) {
        printf(" @ %s:%u:%u", symbol->location.filename, symbol->location.line,
               symbol->location.column);
    }

    printf("\n");
}

static void dump_scope_recursive(const Scope* scope, int indent) {
    if (!scope) {
        return;
    }

    for (int i = 0; i < indent; i++) {
        printf("  ");
    }
    printf("Scope[%s", vj::semantic::scope_type_to_string(scope->type));
    if (scope->name) {
        printf(":%s", scope->name);
    }
    printf("] depth=%u, locals=%u, symbols=%zu\n", scope->depth, scope->local_count,
           vj::semantic::scope_symbol_count(scope));

    // Dump symbols
    vj::utils::hashtable_foreach_impl(scope->symbols, [indent](const char*, void* value) {
        dump_symbol(static_cast<const Symbol*>(value), indent);
    });

    // Dump children (in reverse order since they're linked in reverse)
    Scope const* child = scope->children;
    while (child) {
        dump_scope_recursive(child, indent + 1);
        child = child->next_sibling;
    }
}

void symbol_table_dump(const SymbolTable* table) {
    assert(table != nullptr);

    printf("=== Symbol Table ===\n");
    printf("Total scopes: %u\n", table->scope_count);
    printf("Current depth: %u\n", vj::semantic::symbol_table_depth(table));
    printf("\n");

    dump_scope_recursive(table->global_scope, 0);

    printf("====================\n");
}

SourceLocation source_location_create(const char* filename, uint32_t line, uint32_t column,
                                      uint32_t offset) {
    SourceLocation loc;
    loc.filename = filename;
    loc.line = line;
    loc.column = column;
    loc.offset = offset;
    return loc;
}

}  // namespace vj::semantic

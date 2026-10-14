/**
 * @file scope.c
 * @brief Scope Resolution Implementation
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 */

#include <cstdint>
#include "../utils/vj_alloc.hpp"
#include "vj/hashtable.hpp"
#include "vj/utils/hashtable.hpp"
#include "vj/scope.hpp"
#include "vj/symbol_table.hpp"
#include "vj/scope_impl.hpp"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <assert.h>
#include <vector>

namespace vj::semantic {

#define SCOPE_INITIAL_CAPACITY 16


// ============================================================================
// Internal Helpers
// ============================================================================

// Callback for destroying symbols
static void destroy_symbol(Symbol* symbol) {
    if (symbol) {
        Symbol* overload = symbol->overload_next;
        while (overload) {
            Symbol* next = overload->overload_next;
            vj_heap_free((void*)overload->name);
            vj_heap_free(overload);
            overload = next;
        }
        vj_heap_free((void*)symbol->name);
        // Note: symbol->type and symbol->data are not owned by symbol
        vj_heap_free(symbol);
    }
}

// ============================================================================
// Scope Creation/Destruction
// ============================================================================

Scope* scope_create(ScopeType type, const char* name, Scope* parent) {
    Scope* scope = (Scope*)vj_heap_alloc(sizeof(Scope));
    if (!scope) {
        return nullptr;
    }

    scope->type = type;
    scope->symbols = hashtable_create(SCOPE_INITIAL_CAPACITY);
    if (!scope->symbols) {
        vj_heap_free(scope);
        return nullptr;
    }

    scope->parent = parent;
    scope->children = nullptr;
    scope->last_child = nullptr;
    scope->next_sibling = nullptr;
    scope->depth = parent ? parent->depth + 1 : 0;
    scope->local_count = 0;
    scope->name = name ? vj_heap_strdup(name) : nullptr;
    scope->location = SourceLocation{nullptr, 0, 0, 0};

    // Link as last child of parent (tail-append preserves source order).
    if (parent) {
        if (parent->last_child) {
            parent->last_child->next_sibling = scope;
        } else {
            parent->children = scope;
        }
        parent->last_child = scope;
    }

    return scope;
}

void scope_destroy(Scope* scope) {
    if (!scope) {
        return;
    }

    // Iterative post-order destruction: collect all nodes pre-order, then free
    // in reverse (children before parents). Avoids stack overflow on deep nesting.
    std::vector<Scope*> stack;
    std::vector<Scope*> nodes;
    stack.reserve(64);
    nodes.reserve(64);
    stack.push_back(scope);

    while (!stack.empty()) {
        Scope* cur = stack.back();
        stack.pop_back();
        nodes.push_back(cur);

        // Push children onto work stack
        for (Scope* child = cur->children; child; child = child->next_sibling) {
            stack.push_back(child);
        }
    }

    // Destroy in reverse pre-order (deepest nodes first)
    for (size_t i = nodes.size(); i > 0; i--) {
        Scope* s = nodes[i - 1];
        if (s->symbols) {
            vj::utils::hashtable_foreach_impl(s->symbols, [](const char*, void* value) {
                destroy_symbol(static_cast<Symbol*>(value));
            });
            hashtable_destroy(s->symbols);
        }
        vj_heap_free((void*)s->name);
        vj_heap_free(s);
    }
}

// ============================================================================
// Scope Properties
// ============================================================================

ScopeType scope_type(const Scope* scope) {
    return scope ? scope->type : SCOPE_GLOBAL;
}

const char* scope_type_name(ScopeType type) {
    switch (type) {
        case SCOPE_GLOBAL:
            return "global";
        case SCOPE_FUNCTION:
            return "function";
        case SCOPE_LAMBDA:
            return "lambda";
        case SCOPE_BLOCK:
            return "block";
        case SCOPE_LOOP:
            return "loop";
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

bool scope_is_global(const Scope* scope) {
    return (scope != nullptr) && scope->type == SCOPE_GLOBAL;
}

bool scope_is_function(const Scope* scope) {
    return (scope != nullptr) && scope->type == SCOPE_FUNCTION;
}

bool scope_is_block(const Scope* scope) {
    return (scope != nullptr) && scope->type == SCOPE_BLOCK;
}

bool scope_is_loop(const Scope* scope) {
    return (scope != nullptr) && scope->type == SCOPE_LOOP;
}

uint32_t scope_depth(const Scope* scope) {
    return scope ? scope->depth : 0;
}

uint32_t scope_local_count(const Scope* scope) {
    return scope ? scope->local_count : 0;
}

// ============================================================================
// Scope Navigation
// ============================================================================

Scope* scope_find_enclosing(const Scope* scope, ScopeType type) {
    Scope* current = (Scope*)scope;
    while (current) {
        if (current->type == type) {
            return current;
        }
        current = current->parent;
    }
    return nullptr;
}

Scope* scope_find_function(const Scope* scope) {
    return vj::semantic::scope_find_enclosing(scope, SCOPE_FUNCTION);
}

Scope* scope_find_global(const Scope* scope) {
    Scope* current = (Scope*)scope;
    while (current && current->parent) {
        current = current->parent;
    }
    return current;
}

Scope* scope_find_child_by_name(const Scope* scope, const char* name) {
    if (!scope || !name) {
        return nullptr;
    }

    Scope* child = scope->children;
    while (child) {
        if (child->name && strcmp(child->name, name) == 0) {
            return child;
        }
        child = child->next_sibling;
    }
    return nullptr;
}

// ============================================================================
// Symbol Access
// ============================================================================

bool scope_has_local(const Scope* scope, const char* name) {
    if (!scope || !name) {
        return false;
    }
    return hashtable_has(scope->symbols, name);
}

bool scope_has(const Scope* scope, const char* name) {
    if (!name) {
        return false;
    }

    const Scope* current = scope;
    while (current) {
        if (hashtable_has(current->symbols, name)) {
            return true;
        }
        current = current->parent;
    }
    return false;
}

struct Symbol* scope_get_local(const Scope* scope, const char* name) {
    if (!scope || !name) {
        return nullptr;
    }
    return (struct Symbol*)hashtable_get(scope->symbols, name);
}

struct Symbol* scope_get(const Scope* scope, const char* name) {
    if (!name) {
        return nullptr;
    }

    const Scope* current = scope;
    while (current) {
        struct Symbol* sym = (struct Symbol*)hashtable_get(current->symbols, name);
        if (sym) {
            return sym;
        }
        current = current->parent;
    }
    return nullptr;
}

// ============================================================================
// Iteration
// ============================================================================

void scope_foreach_symbol(const Scope* scope, const ScopeSymbolVisitor& visitor) {
    if (!scope || !visitor) {
        return;
    }

    vj::utils::hashtable_foreach_impl(scope->symbols, [&visitor](const char*, void* value) {
        visitor(static_cast<Symbol*>(value));
    });
}

void scope_foreach_child(const Scope* scope, const ScopeChildVisitor& visitor) {
    if (!scope || !visitor) {
        return;
    }

    Scope* child = scope->children;
    while (child) {
        Scope* next = child->next_sibling;
        visitor(child);
        child = next;
    }
}

// ============================================================================
// Debugging
// ============================================================================

static void print_symbol_callback(struct Symbol* symbol, int indent) {
    for (int i = 0; i < indent; i++) {
        printf("  ");
    }
    printf("  - %s\n", symbol->name);
}

void scope_print(const Scope* scope, int indent) {
    if (!scope) {
        return;
    }

    for (int i = 0; i < indent; i++) {
        printf("  ");
    }
    printf("[%s scope", vj::semantic::scope_type_name(scope->type));
    if (scope->name) {
        printf(": %s", scope->name);
    }
    printf("] (depth=%u, locals=%u)\n", scope->depth, scope->local_count);

    // Print symbols
    vj::semantic::scope_foreach_symbol(scope, [&indent](Symbol* symbol) {
        print_symbol_callback(symbol, indent);
    });

    // Print children
    Scope const* child = scope->children;
    while (child) {
        vj::semantic::scope_print(child, indent + 1);
        child = child->next_sibling;
    }
}

void scope_print_symbols(const Scope* scope) {
    if (!scope) {
        return;
    }

    printf("Symbols in %s scope", vj::semantic::scope_type_name(scope->type));
    if (scope->name) {
        printf(" '%s'", scope->name);
    }
    printf(":\n");

    int indent = 0;
    vj::semantic::scope_foreach_symbol(scope, [&indent](Symbol* symbol) {
        print_symbol_callback(symbol, indent);
    });
}

}  // namespace vj::semantic

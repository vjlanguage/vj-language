#include "vj/scope.hpp"
#include "vj/scope_impl.hpp"

Scope* scope_create(ScopeType type, const char* name, Scope* parent) {
    return vj::semantic::scope_create(type, name, parent);
}
void scope_destroy(Scope* scope) { vj::semantic::scope_destroy(scope); }
const char* scope_type_name(ScopeType type) { return vj::semantic::scope_type_name(type); }
bool scope_is_global(const Scope* scope) { return vj::semantic::scope_is_global(scope); }
bool scope_is_function(const Scope* scope) { return vj::semantic::scope_is_function(scope); }
bool scope_is_block(const Scope* scope) { return vj::semantic::scope_is_block(scope); }
bool scope_is_loop(const Scope* scope) { return vj::semantic::scope_is_loop(scope); }
uint32_t scope_depth(const Scope* scope) { return vj::semantic::scope_depth(scope); }
uint32_t scope_local_count(const Scope* scope) { return vj::semantic::scope_local_count(scope); }
Scope* scope_find_enclosing(const Scope* scope, ScopeType type) {
    return vj::semantic::scope_find_enclosing(scope, type);
}
Scope* scope_find_function(const Scope* scope) { return vj::semantic::scope_find_function(scope); }
Scope* scope_find_global(const Scope* scope) { return vj::semantic::scope_find_global(scope); }
Scope* scope_find_child_by_name(const Scope* scope, const char* name) {
    return vj::semantic::scope_find_child_by_name(scope, name);
}
bool scope_has_local(const Scope* scope, const char* name) {
    return vj::semantic::scope_has_local(scope, name);
}
bool scope_has(const Scope* scope, const char* name) { return vj::semantic::scope_has(scope, name); }
void scope_foreach_symbol(const Scope* scope, ScopeSymbolIterator* iter, void* userdata) {
    if (!iter) return;
    vj::semantic::scope_foreach_symbol(scope, [iter, userdata](Symbol* symbol) {
        iter(symbol, userdata);
    });
}
void scope_foreach_child(const Scope* scope, ScopeChildIterator* iter, void* userdata) {
    if (!iter) return;
    vj::semantic::scope_foreach_child(scope, [iter, userdata](Scope* child) {
        iter(child, userdata);
    });
}
void scope_print(const Scope* scope, int indent) { vj::semantic::scope_print(scope, indent); }
void scope_print_symbols(const Scope* scope) { vj::semantic::scope_print_symbols(scope); }

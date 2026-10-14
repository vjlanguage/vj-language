#pragma once

#include "vj/scope.hpp"
#include <functional>

namespace vj::semantic {

using ScopeSymbolVisitor = std::function<void(Symbol*)>;
using ScopeChildVisitor = std::function<void(Scope*)>;

Scope* scope_create(ScopeType type, const char* name, Scope* parent);
void scope_destroy(Scope* scope);
ScopeType scope_type(const Scope* scope);
const char* scope_type_name(ScopeType type);
bool scope_is_global(const Scope* scope);
bool scope_is_function(const Scope* scope);
bool scope_is_block(const Scope* scope);
bool scope_is_loop(const Scope* scope);
uint32_t scope_depth(const Scope* scope);
uint32_t scope_local_count(const Scope* scope);
Scope* scope_find_enclosing(const Scope* scope, ScopeType type);
Scope* scope_find_function(const Scope* scope);
Scope* scope_find_global(const Scope* scope);
Scope* scope_find_child_by_name(const Scope* scope, const char* name);
bool scope_has_local(const Scope* scope, const char* name);
bool scope_has(const Scope* scope, const char* name);
void scope_foreach_symbol(const Scope* scope, const ScopeSymbolVisitor& visitor);
void scope_foreach_child(const Scope* scope, const ScopeChildVisitor& visitor);
void scope_print(const Scope* scope, int indent);
void scope_print_symbols(const Scope* scope);

}  // namespace vj::semantic

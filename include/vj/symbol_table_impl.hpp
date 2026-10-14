#pragma once

#include "vj/symbol_table.hpp"
#include <functional>

namespace vj::semantic {

using SymbolVisitor = std::function<void(Symbol*)>;

SymbolTable* symbol_table_create();
SymbolTable* symbol_table_clone_for_worker(const SymbolTable* source);
void symbol_table_destroy(SymbolTable* table);
Scope* symbol_table_enter_scope(SymbolTable* table, ScopeType type, const char* name);
void symbol_table_exit_scope(SymbolTable* table);
Scope* symbol_table_current_scope(const SymbolTable* table);
Scope* symbol_table_global_scope(const SymbolTable* table);
uint32_t symbol_table_depth(const SymbolTable* table);
Scope* symbol_table_find_enclosing_scope(const SymbolTable* table, ScopeType type);
Symbol* symbol_table_define(SymbolTable* table, const char* name, SymbolKind kind,
                            uint32_t flags, SourceLocation location);
Symbol* symbol_table_define_in_scope(Scope* scope, const char* name, SymbolKind kind,
                                     uint32_t flags, SourceLocation location);
Symbol* symbol_table_define_overload(SymbolTable* table, const char* name,
                                     uint32_t flags, SourceLocation location);
const Symbol* symbol_table_overload_next(const Symbol* symbol);
bool symbol_table_symbol_visible(const SymbolTable* table, const Symbol* symbol);
const Symbol* symbol_table_lookup(const SymbolTable* table, const char* name);
Symbol* symbol_table_lookup(SymbolTable* table, const char* name);
const Symbol* symbol_table_lookup_local(const SymbolTable* table, const char* name);
Symbol* symbol_table_lookup_local(SymbolTable* table, const char* name);
const Symbol* symbol_table_lookup_in_scope(const Scope* scope, const char* name);
Symbol* symbol_table_lookup_in_scope(Scope* scope, const char* name);
bool symbol_table_has_local(const SymbolTable* table, const char* name);
bool symbol_table_has(const SymbolTable* table, const char* name);
void symbol_set_type(Symbol* symbol, struct Type* type);
void symbol_set_data(Symbol* symbol, void* data);
void symbol_add_flags(Symbol* symbol, uint32_t flags);
void symbol_remove_flags(Symbol* symbol, uint32_t flags);
bool symbol_has_flags(const Symbol* symbol, uint32_t flags);
void symbol_mark_initialized(Symbol* symbol);
void symbol_set_visibility(Symbol* symbol, Visibility level, const char* visibility_path,
                           const char* module_path);
void scope_foreach(const Scope* scope, const SymbolVisitor& visitor);
void symbol_table_foreach(const SymbolTable* table, const SymbolVisitor& visitor);
const char* symbol_kind_to_string(SymbolKind kind);
const char* scope_type_to_string(ScopeType type);
size_t scope_symbol_count(const Scope* scope);
void symbol_table_dump(const SymbolTable* table);
SourceLocation source_location_create(const char* filename, uint32_t line,
                                      uint32_t column, uint32_t offset);

}  // namespace vj::semantic

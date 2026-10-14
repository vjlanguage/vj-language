#include "vj/symbol_table.hpp"
#include "vj/symbol_table_impl.hpp"

using enum Visibility;

SymbolTable* symbol_table_create(void) { return vj::semantic::symbol_table_create(); }
SymbolTable* symbol_table_clone_for_worker(const SymbolTable* source) {
    return vj::semantic::symbol_table_clone_for_worker(source);
}
void symbol_table_destroy(SymbolTable* table) { vj::semantic::symbol_table_destroy(table); }
Scope* symbol_table_enter_scope(SymbolTable* table, ScopeType type, const char* name) {
    return vj::semantic::symbol_table_enter_scope(table, type, name);
}
void symbol_table_exit_scope(SymbolTable* table) { vj::semantic::symbol_table_exit_scope(table); }
Scope* symbol_table_current_scope(const SymbolTable* table) {
    return vj::semantic::symbol_table_current_scope(table);
}
Scope* symbol_table_global_scope(const SymbolTable* table) {
    return vj::semantic::symbol_table_global_scope(table);
}
uint32_t symbol_table_depth(const SymbolTable* table) {
    return vj::semantic::symbol_table_depth(table);
}
Scope* symbol_table_find_enclosing_scope(const SymbolTable* table, ScopeType type) {
    return vj::semantic::symbol_table_find_enclosing_scope(table, type);
}
Symbol* symbol_table_define(SymbolTable* table, const char* name, SymbolKind kind,
                            uint32_t flags, SourceLocation location) {
    return vj::semantic::symbol_table_define(table, name, kind, flags, location);
}
Symbol* symbol_table_define_in_scope(Scope* scope, const char* name, SymbolKind kind,
                                     uint32_t flags, SourceLocation location) {
    return vj::semantic::symbol_table_define_in_scope(scope, name, kind, flags, location);
}
Symbol* symbol_table_define_overload(SymbolTable* table, const char* name,
                                     uint32_t flags, SourceLocation location) {
    return vj::semantic::symbol_table_define_overload(table, name, flags, location);
}
const Symbol* symbol_table_overload_next(const Symbol* symbol) {
    return vj::semantic::symbol_table_overload_next(symbol);
}
const Symbol* symbol_table_lookup(const SymbolTable* table, const char* name) {
    return vj::semantic::symbol_table_lookup(table, name);
}
Symbol* symbol_table_lookup(SymbolTable* table, const char* name) {
    return vj::semantic::symbol_table_lookup(table, name);
}

bool symbol_table_symbol_visible(const SymbolTable* table, const Symbol* symbol) {
    return vj::semantic::symbol_table_symbol_visible(table, symbol);
}
const Symbol* symbol_table_lookup_local(const SymbolTable* table, const char* name) {
    return vj::semantic::symbol_table_lookup_local(table, name);
}
Symbol* symbol_table_lookup_local(SymbolTable* table, const char* name) {
    return vj::semantic::symbol_table_lookup_local(table, name);
}
const Symbol* symbol_table_lookup_in_scope(const Scope* scope, const char* name) {
    return vj::semantic::symbol_table_lookup_in_scope(scope, name);
}
Symbol* symbol_table_lookup_in_scope(Scope* scope, const char* name) {
    return vj::semantic::symbol_table_lookup_in_scope(scope, name);
}
bool symbol_table_has_local(const SymbolTable* table, const char* name) {
    return vj::semantic::symbol_table_has_local(table, name);
}
bool symbol_table_has(const SymbolTable* table, const char* name) {
    return vj::semantic::symbol_table_has(table, name);
}
void symbol_set_type(Symbol* symbol, struct Type* type) { vj::semantic::symbol_set_type(symbol, type); }
void symbol_set_data(Symbol* symbol, void* data) { vj::semantic::symbol_set_data(symbol, data); }
void symbol_add_flags(Symbol* symbol, uint32_t flags) { vj::semantic::symbol_add_flags(symbol, flags); }
void symbol_remove_flags(Symbol* symbol, uint32_t flags) { vj::semantic::symbol_remove_flags(symbol, flags); }
bool symbol_has_flags(const Symbol* symbol, uint32_t flags) {
    return vj::semantic::symbol_has_flags(symbol, flags);
}
void symbol_mark_initialized(Symbol* symbol) { vj::semantic::symbol_mark_initialized(symbol); }
void symbol_set_visibility(Symbol* symbol, Visibility level, const char* visibility_path,
                           const char* module_path) {
    vj::semantic::symbol_set_visibility(symbol, level, visibility_path, module_path);
}
void scope_foreach(const Scope* scope, SymbolIterator* iter, void* userdata) {
    if (!iter) return;
    vj::semantic::scope_foreach(scope, [iter, userdata](Symbol* symbol) {
        iter(symbol, userdata);
    });
}
void symbol_table_foreach(const SymbolTable* table, SymbolIterator* iter, void* userdata) {
    if (!iter) return;
    vj::semantic::symbol_table_foreach(table, [iter, userdata](Symbol* symbol) {
        iter(symbol, userdata);
    });
}
const char* symbol_kind_to_string(SymbolKind kind) { return vj::semantic::symbol_kind_to_string(kind); }
const char* scope_type_to_string(ScopeType type) { return vj::semantic::scope_type_to_string(type); }
size_t scope_symbol_count(const Scope* scope) { return vj::semantic::scope_symbol_count(scope); }
void symbol_table_dump(const SymbolTable* table) { vj::semantic::symbol_table_dump(table); }
SourceLocation source_location_create(const char* filename, uint32_t line,
                                      uint32_t column, uint32_t offset) {
    return vj::semantic::source_location_create(filename, line, column, offset);
}

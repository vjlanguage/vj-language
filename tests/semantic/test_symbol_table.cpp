// Symbol table tests for vjlanguage
#include "../test.h"
#include "vj/scope.hpp"
#include "vj/module.hpp"
#include "vj/symbol_table.hpp"
#include "vj/symbol_table_impl.hpp"

#include <cstdlib>
#include <cstring>
#include <type_traits>
#include <utility>

static_assert(std::is_same_v<decltype(symbol_table_lookup(
    std::declval<const SymbolTable*>(), "value")), const Symbol*>);
static_assert(std::is_same_v<decltype(symbol_table_lookup_local(
    std::declval<const SymbolTable*>(), "value")), const Symbol*>);
static_assert(std::is_same_v<decltype(symbol_table_lookup_in_scope(
    std::declval<const Scope*>(), "value")), const Symbol*>);
static_assert(std::is_same_v<decltype(vj::semantic::symbol_table_lookup(
    std::declval<const SymbolTable*>(), "value")), const Symbol*>);
static_assert(std::is_same_v<decltype(vj::semantic::symbol_table_lookup_local(
    std::declval<const SymbolTable*>(), "value")), const Symbol*>);
static_assert(std::is_same_v<decltype(vj::semantic::symbol_table_lookup_in_scope(
    std::declval<const Scope*>(), "value")), const Symbol*>);
static_assert(std::is_same_v<decltype(symbol_table_lookup(
    std::declval<SymbolTable*>(), "value")), Symbol*>);


// ============================================================================
// Basic Creation Tests
// ============================================================================

static void test_symbol_table_create(void) {
    SymbolTable* table = symbol_table_create();
    TEST_ASSERT(table != nullptr, "symbol_table_create should return non-null");
    TEST_ASSERT(symbol_table_current_scope(table) != nullptr, "should have current scope");
    TEST_ASSERT(symbol_table_global_scope(table) != nullptr, "should have global scope");
    TEST_ASSERT(symbol_table_current_scope(table) == symbol_table_global_scope(table),
                "current scope should be global scope initially");
    TEST_ASSERT(symbol_table_depth(table) == 0, "initial depth should be 0");
    symbol_table_destroy(table);
}

static void test_symbol_table_destroy_null(void) {
    // Should not crash
    symbol_table_destroy(nullptr);
}

// ============================================================================
// Symbol Definition Tests
// ============================================================================

static void test_define_single_symbol(void) {
    SymbolTable* table = symbol_table_create();
    SourceLocation const loc = source_location_create("test.vj", 1, 1, 0);

    Symbol const* sym = symbol_table_define(table, "x", SYMBOL_VARIABLE, SYMBOL_FLAG_NONE, loc);
    TEST_ASSERT(sym != nullptr, "should define symbol successfully");
    TEST_ASSERT(strcmp(sym->name, "x") == 0, "symbol name should be 'x'");
    TEST_ASSERT(sym->kind == SYMBOL_VARIABLE, "symbol kind should be VARIABLE");
    TEST_ASSERT(sym->scope_depth == 0, "symbol should be at depth 0");
    
    symbol_table_destroy(table);
}

static void test_define_symbol_initializes_link_name_null(void) {
    SymbolTable* table = symbol_table_create();
    SourceLocation const loc = source_location_create("test.vj", 1, 1, 0);

    Symbol const* sym =
        symbol_table_define(table, "handlerAlias", SYMBOL_FUNCTION, SYMBOL_FLAG_IMPORTED, loc);
    TEST_ASSERT(sym != nullptr, "should define imported symbol successfully");
    TEST_ASSERT(sym->link_name == nullptr, "new symbols should start with null link_name");
    TEST_ASSERT(sym->definition_owner == nullptr,
                "unbound symbols must start without a defining module");
    TEST_ASSERT(sym->compiler_host_identity == 0,
                "ordinary imported symbols must not acquire compiler host identity");

    symbol_table_destroy(table);
}

static void test_clone_retains_compiler_host_identity(void) {
    SymbolTable* table = symbol_table_create();
    SourceLocation const loc = source_location_create("<builtin>", 0, 0, 0);
    Symbol* host = symbol_table_define(table, "compilerHost", SYMBOL_FUNCTION,
                                     SYMBOL_FLAG_BUILTIN, loc);
    TEST_ASSERT(host != nullptr, "compiler host symbol should be defined");
    host->compiler_host_identity = 1;
    VJModule owner = {};
    host->definition_owner = &owner;
    SymbolTable* clone = symbol_table_clone_for_worker(table);
    TEST_ASSERT(clone != nullptr, "symbol table clone should succeed");
    const Symbol* copied = symbol_table_lookup(clone, "compilerHost");
    TEST_ASSERT(copied && copied->compiler_host_identity == 1,
                "cloning must preserve the compiler host capability identity");
    TEST_ASSERT(copied && copied->definition_owner == &owner,
                "cloning must preserve the borrowed defining module identity");
    symbol_table_destroy(clone);
    symbol_table_destroy(table);
}

static void test_builtin_rebinding_clears_provenance(void) {
    SymbolTable* table = symbol_table_create();
    SourceLocation const loc = source_location_create("user.vj", 1, 1, 0);
    Symbol* symbol = symbol_table_define(table, "host", SYMBOL_FUNCTION,
                                        SYMBOL_FLAG_BUILTIN, loc);
    TEST_ASSERT(symbol != nullptr, "builtin should be defined");
    const char* name = symbol->name;
    const uint32_t index = symbol->index;
    symbol->compiler_host_identity = 8;
    VJModule owner = {};
    symbol->definition_owner = &owner;
    symbol->module_path = "std.io";
    symbol->link_name = "std.io::host";
    vj::semantic::symbol_rebind_builtin(symbol, SYMBOL_FUNCTION, SYMBOL_FLAG_NONE, loc);
    TEST_ASSERT(symbol->compiler_host_identity == 0 && symbol->module_path == nullptr &&
                    symbol->link_name == nullptr && symbol->definition_owner == nullptr &&
                    symbol->flags == SYMBOL_FLAG_NONE,
                "source ownership must clear builtin capability and linkage");
    TEST_ASSERT(symbol->name == name && symbol->index == index &&
                    symbol_table_lookup(table, "host") == symbol,
                "rebinding must retain the canonical table entry");
    symbol_table_destroy(table);
}

static void test_declaring_scope_identity_and_clone(void) {
    SymbolTable* table = symbol_table_create();
    SourceLocation const loc = source_location_create("scope.vj", 1, 1, 0);
    Scope* firstScope = symbol_table_enter_scope(table, SCOPE_FUNCTION, "first");
    Symbol* first = symbol_table_define(table, "value", SYMBOL_PARAMETER, 0, loc);
    Symbol* function = symbol_table_define(table, "callback", SYMBOL_FUNCTION, 0, loc);
    Symbol* overload = symbol_table_define_overload(table, "callback", 0, loc);
    TEST_ASSERT(first && function && overload, "definitions must succeed");
    TEST_ASSERT(first->declaring_scope == firstScope &&
                    overload->declaring_scope == firstScope,
                "parameters and overloads must identify their actual scope");
    symbol_table_exit_scope(table);
    Scope* secondScope = symbol_table_enter_scope(table, SCOPE_FUNCTION, "second");
    Symbol* second = symbol_table_define(table, "value", SYMBOL_PARAMETER, 0, loc);
    TEST_ASSERT(second && first->scope_depth == second->scope_depth &&
                    first->declaring_scope != second->declaring_scope &&
                    second->declaring_scope == secondScope,
                "sibling scopes with equal depth must retain distinct identities");
    symbol_table_exit_scope(table);
    SymbolTable* clone = symbol_table_clone_for_worker(table);
    TEST_ASSERT(clone != nullptr, "worker clone must succeed");
    Scope* copiedScope = clone->global_scope->children;
    Symbol* copied = symbol_table_lookup_in_scope(copiedScope, "value");
    Symbol* copiedFunction = symbol_table_lookup_in_scope(copiedScope, "callback");
    TEST_ASSERT(copied && copied->declaring_scope == copiedScope &&
                    copiedScope != firstScope,
                "cloned declarations must belong to the destination scope");
    TEST_ASSERT(copiedFunction && copiedFunction->overload_next &&
                    copiedFunction->overload_next->declaring_scope == copiedScope,
                "cloned overloads must also belong to the destination scope");
    symbol_table_destroy(table);
    TEST_ASSERT(copied->declaring_scope == copiedScope,
                "destination scope identity must survive source destruction");
    symbol_table_destroy(clone);
}

static void test_define_multiple_symbols(void) {
    SymbolTable* table = symbol_table_create();
    SourceLocation const loc = source_location_create("test.vj", 1, 1, 0);

    Symbol const* x = symbol_table_define(table, "x", SYMBOL_VARIABLE, SYMBOL_FLAG_NONE, loc);
    Symbol const* y = symbol_table_define(table, "y", SYMBOL_VARIABLE, SYMBOL_FLAG_MUTABLE, loc);
    Symbol const* add = symbol_table_define(table, "add", SYMBOL_FUNCTION, SYMBOL_FLAG_NONE, loc);

    TEST_ASSERT(x != nullptr, "should define x");
    TEST_ASSERT(y != nullptr, "should define y");
    TEST_ASSERT(add != nullptr, "should define add");
    
    TEST_ASSERT(symbol_has_flags(y, SYMBOL_FLAG_MUTABLE), "y should be mutable");
    TEST_ASSERT(!symbol_has_flags(x, SYMBOL_FLAG_MUTABLE), "x should not be mutable");
    
    symbol_table_destroy(table);
}

static void test_define_duplicate_symbol(void) {
    SymbolTable* table = symbol_table_create();
    SourceLocation const loc = source_location_create("test.vj", 1, 1, 0);

    Symbol const* first = symbol_table_define(table, "x", SYMBOL_VARIABLE, SYMBOL_FLAG_NONE, loc);
    Symbol const* second = symbol_table_define(table, "x", SYMBOL_VARIABLE, SYMBOL_FLAG_NONE, loc);

    TEST_ASSERT(first != nullptr, "first definition should succeed");
    TEST_ASSERT(second == nullptr, "duplicate definition should return nullptr");
    
    symbol_table_destroy(table);
}

// ============================================================================
// Symbol Lookup Tests
// ============================================================================

static void test_lookup_existing_symbol(void) {
    SymbolTable* table = symbol_table_create();
    SourceLocation const loc = source_location_create("test.vj", 1, 1, 0);

    symbol_table_define(table, "foo", SYMBOL_FUNCTION, SYMBOL_FLAG_NONE, loc);

    Symbol const* found = symbol_table_lookup(table, "foo");
    TEST_ASSERT(found != nullptr, "should find existing symbol");
    TEST_ASSERT(strcmp(found->name, "foo") == 0, "found symbol should have correct name");
    TEST_ASSERT(found->kind == SYMBOL_FUNCTION, "found symbol should have correct kind");
    
    symbol_table_destroy(table);
}

static void test_const_lookup_retains_identity_and_shadowing(void) {
    auto* table = symbol_table_create();
    TEST_ASSERT(table != nullptr, "table should be created");
    const auto location = source_location_create("lookup.vj", 1, 1, 0);
    auto* outer = symbol_table_define(table, "value", SYMBOL_VARIABLE,
                                      SYMBOL_FLAG_INITIALIZED, location);
    TEST_ASSERT(outer != nullptr, "outer declaration should be defined");
    unsigned char snapshot[sizeof(Symbol)];
    std::memcpy(snapshot, outer, sizeof(Symbol));
    const SymbolTable* read = table;
    const Scope* global = table->global_scope;
    TEST_ASSERT(symbol_table_lookup(read, "value") == outer,
                "read lookup must retain canonical declaration identity");
    TEST_ASSERT(symbol_table_lookup_local(read, "value") == outer,
                "read local lookup must retain canonical declaration identity");
    TEST_ASSERT(symbol_table_lookup_in_scope(global, "value") == outer,
                "read scope lookup must retain canonical declaration identity");
    TEST_ASSERT(symbol_table_enter_scope(table, SCOPE_BLOCK, "candidate") != nullptr,
                "candidate lexical scope should be created");
    TEST_ASSERT(symbol_table_lookup(read, "value") == outer,
                "read lookup must search enclosing lexical scopes");
    TEST_ASSERT(symbol_table_lookup_local(read, "value") == nullptr,
                "local lookup must not borrow enclosing declarations");
    auto* inner = symbol_table_define(table, "value", SYMBOL_VARIABLE,
                                      SYMBOL_FLAG_NONE, location);
    TEST_ASSERT(inner != nullptr && inner != outer, "shadow must be a new declaration");
    TEST_ASSERT(symbol_table_lookup(read, "value") == inner,
                "read lookup must honor lexical shadowing");
    TEST_ASSERT(vj::semantic::symbol_table_lookup(read, "value") == inner,
                "namespace and public lookup must agree");
    TEST_ASSERT(symbol_table_lookup_in_scope(global, "value") == outer,
                "direct global lookup must retain the outer identity");
    TEST_ASSERT(symbol_table_lookup(read, "missing") == nullptr,
                "missing read lookup must not define a declaration");
    symbol_table_exit_scope(table);
    TEST_ASSERT(symbol_table_lookup(read, "value") == outer,
                "leaving the scope must expose the original declaration");
    TEST_ASSERT(std::memcmp(outer, snapshot, sizeof(Symbol)) == 0,
                "read resolution must not modify accepted declaration metadata");
    symbol_table_destroy(table);
}

static void test_lookup_nonexistent_symbol(void) {
    SymbolTable* table = symbol_table_create();

    Symbol const* found = symbol_table_lookup(table, "nonexistent");
    TEST_ASSERT(found == nullptr, "should not find nonexistent symbol");
    
    symbol_table_destroy(table);
}

static void test_has_symbol(void) {
    SymbolTable* table = symbol_table_create();
    SourceLocation const loc = source_location_create("test.vj", 1, 1, 0);

    symbol_table_define(table, "exists", SYMBOL_VARIABLE, SYMBOL_FLAG_NONE, loc);
    
    TEST_ASSERT(symbol_table_has(table, "exists"), "should have 'exists'");
    TEST_ASSERT(!symbol_table_has(table, "missing"), "should not have 'missing'");
    
    symbol_table_destroy(table);
}

// ============================================================================
// Scope Tests
// ============================================================================

static void test_enter_exit_scope(void) {
    SymbolTable* table = symbol_table_create();
    
    TEST_ASSERT(symbol_table_depth(table) == 0, "initial depth should be 0");

    Scope const* func_scope = symbol_table_enter_scope(table, SCOPE_FUNCTION, "myFunc");
    TEST_ASSERT(func_scope != nullptr, "should create function scope");
    TEST_ASSERT(symbol_table_depth(table) == 1, "depth should be 1 after entering scope");
    TEST_ASSERT(symbol_table_current_scope(table) == func_scope, "current scope should be function scope");

    Scope const* block_scope = symbol_table_enter_scope(table, SCOPE_BLOCK, nullptr);
    TEST_ASSERT(block_scope != nullptr, "should create block scope");
    TEST_ASSERT(symbol_table_depth(table) == 2, "depth should be 2");
    
    symbol_table_exit_scope(table);
    TEST_ASSERT(symbol_table_depth(table) == 1, "depth should be 1 after exit");
    TEST_ASSERT(symbol_table_current_scope(table) == func_scope, "should return to function scope");
    
    symbol_table_exit_scope(table);
    TEST_ASSERT(symbol_table_depth(table) == 0, "depth should be 0");
    TEST_ASSERT(symbol_table_current_scope(table) == symbol_table_global_scope(table),
                "should return to global scope");
    
    symbol_table_destroy(table);
}

static void test_nested_scope_lookup(void) {
    SymbolTable* table = symbol_table_create();
    SourceLocation const loc = source_location_create("test.vj", 1, 1, 0);

    // Define global variable
    symbol_table_define(table, "global_var", SYMBOL_VARIABLE, SYMBOL_FLAG_NONE, loc);
    
    // Enter function scope
    symbol_table_enter_scope(table, SCOPE_FUNCTION, "myFunc");
    symbol_table_define(table, "local_var", SYMBOL_VARIABLE, SYMBOL_FLAG_NONE, loc);
    
    // Should find local variable
    Symbol const* local = symbol_table_lookup(table, "local_var");
    TEST_ASSERT(local != nullptr, "should find local variable");
    TEST_ASSERT(local->scope_depth == 1, "local should be at depth 1");
    
    // Should find global variable through scope chain
    Symbol const* global = symbol_table_lookup(table, "global_var");
    TEST_ASSERT(global != nullptr, "should find global variable from nested scope");
    TEST_ASSERT(global->scope_depth == 0, "global should be at depth 0");
    
    // lookup_local should only find local
    TEST_ASSERT(symbol_table_lookup_local(table, "local_var") != nullptr, 
                "lookup_local should find local_var");
    TEST_ASSERT(symbol_table_lookup_local(table, "global_var") == nullptr,
                "lookup_local should not find global_var");
    
    symbol_table_exit_scope(table);
    
    // After exiting, local should not be visible
    TEST_ASSERT(symbol_table_lookup(table, "local_var") == nullptr,
                "local_var should not be visible after exiting scope");
    TEST_ASSERT(symbol_table_lookup(table, "global_var") != nullptr,
                "global_var should still be visible");
    
    symbol_table_destroy(table);
}

static void test_shadowing(void) {
    SymbolTable* table = symbol_table_create();
    SourceLocation const loc = source_location_create("test.vj", 1, 1, 0);

    // Define global x
    Symbol* global_x = symbol_table_define(table, "x", SYMBOL_VARIABLE, SYMBOL_FLAG_NONE, loc);
    global_x->index = 100; // Mark for identification
    
    // Enter new scope
    symbol_table_enter_scope(table, SCOPE_BLOCK, nullptr);
    
    // Define local x (shadows global)
    Symbol* local_x = symbol_table_define(table, "x", SYMBOL_VARIABLE, SYMBOL_FLAG_MUTABLE, loc);
    local_x->index = 200; // Mark for identification
    
    // Lookup should find local (shadowing) x
    Symbol const* found = symbol_table_lookup(table, "x");
    TEST_ASSERT(found != nullptr, "should find x");
    TEST_ASSERT(found->index == 200, "should find local x, not global");
    TEST_ASSERT(symbol_has_flags(found, SYMBOL_FLAG_MUTABLE), "local x should be mutable");
    
    symbol_table_exit_scope(table);
    
    // After exit, should find global x
    found = symbol_table_lookup(table, "x");
    TEST_ASSERT(found != nullptr, "should find x");
    TEST_ASSERT(found->index == 100, "should find global x after exiting");
    
    symbol_table_destroy(table);
}

// ============================================================================
// Symbol Flags Tests
// ============================================================================

static void test_symbol_flags(void) {
    SymbolTable* table = symbol_table_create();
    SourceLocation const loc = source_location_create("test.vj", 1, 1, 0);

    Symbol* sym = symbol_table_define(table, "x", SYMBOL_VARIABLE, SYMBOL_FLAG_NONE, loc);
    
    TEST_ASSERT(!symbol_has_flags(sym, SYMBOL_FLAG_INITIALIZED), "should not be initialized");
    
    symbol_mark_initialized(sym);
    TEST_ASSERT(symbol_has_flags(sym, SYMBOL_FLAG_INITIALIZED), "should be initialized");
    
    // Test adding multiple flags
    symbol_add_flags(sym, SYMBOL_FLAG_EXPORTED | SYMBOL_FLAG_MUTABLE);
    TEST_ASSERT(symbol_has_flags(sym, SYMBOL_FLAG_EXPORTED), "should be exported");
    TEST_ASSERT(symbol_has_flags(sym, SYMBOL_FLAG_MUTABLE), "should be mutable");
    
    // Test removing flags
    symbol_remove_flags(sym, SYMBOL_FLAG_MUTABLE);
    TEST_ASSERT(!symbol_has_flags(sym, SYMBOL_FLAG_MUTABLE), "should not be mutable after removal");
    TEST_ASSERT(symbol_has_flags(sym, SYMBOL_FLAG_EXPORTED), "exported should still be set");
    
    symbol_table_destroy(table);
}

// ============================================================================
// Find Enclosing Scope Tests
// ============================================================================

static void test_find_enclosing_scope(void) {
    SymbolTable* table = symbol_table_create();
    
    // Enter function scope
    Scope const* func = symbol_table_enter_scope(table, SCOPE_FUNCTION, "myFunc");

    // Enter block scope
    symbol_table_enter_scope(table, SCOPE_BLOCK, nullptr);
    
    // Enter another block
    symbol_table_enter_scope(table, SCOPE_BLOCK, nullptr);
    
    // Find enclosing function scope
    Scope const* found_func = symbol_table_find_enclosing_scope(table, SCOPE_FUNCTION);
    TEST_ASSERT(found_func == func, "should find the enclosing function scope");
    
    // Find enclosing global scope
    Scope const* found_global = symbol_table_find_enclosing_scope(table, SCOPE_GLOBAL);
    TEST_ASSERT(found_global == symbol_table_global_scope(table), 
                "should find the global scope");
    
    // Try to find a scope type that doesn't exist in chain
    Scope const* found_struct = symbol_table_find_enclosing_scope(table, SCOPE_STRUCT);
    TEST_ASSERT(found_struct == nullptr, "should not find struct scope");
    
    symbol_table_destroy(table);
}

// ============================================================================
// Iteration Tests
// ============================================================================

namespace {
typedef struct {
    int count;
    bool found_x;
    bool found_y;
} IterTestData;
}  // namespace

static void count_symbols(Symbol* symbol, void* userdata) {
    IterTestData* data = (IterTestData*)userdata;
    data->count++;
    if (strcmp(symbol->name, "x") == 0) data->found_x = true;
    if (strcmp(symbol->name, "y") == 0) data->found_y = true;
}

static void test_scope_foreach(void) {
    SymbolTable* table = symbol_table_create();
    SourceLocation const loc = source_location_create("test.vj", 1, 1, 0);

    symbol_table_define(table, "x", SYMBOL_VARIABLE, SYMBOL_FLAG_NONE, loc);
    symbol_table_define(table, "y", SYMBOL_VARIABLE, SYMBOL_FLAG_NONE, loc);
    
    IterTestData data = {0, false, false};
    scope_foreach(symbol_table_current_scope(table), count_symbols, &data);
    
    TEST_ASSERT(data.count == 2, "should count 2 symbols");
    TEST_ASSERT(data.found_x, "should find x");
    TEST_ASSERT(data.found_y, "should find y");
    
    symbol_table_destroy(table);
}

static void test_symbol_table_foreach(void) {
    SymbolTable* table = symbol_table_create();
    SourceLocation const loc = source_location_create("test.vj", 1, 1, 0);

    // Global symbols
    symbol_table_define(table, "global", SYMBOL_VARIABLE, SYMBOL_FLAG_NONE, loc);
    
    // Enter function and add local
    symbol_table_enter_scope(table, SCOPE_FUNCTION, "func");
    symbol_table_define(table, "local", SYMBOL_VARIABLE, SYMBOL_FLAG_NONE, loc);
    
    IterTestData data = {0, false, false};
    symbol_table_foreach(table, count_symbols, &data);
    
    // Should count symbols from both current scope and parent scopes
    TEST_ASSERT(data.count == 2, "should count symbols from scope chain");
    
    symbol_table_destroy(table);
}

// ============================================================================
// Utility Tests
// ============================================================================

static void test_symbol_kind_to_string(void) {
    TEST_ASSERT(strcmp(symbol_kind_to_string(SYMBOL_VARIABLE), "variable") == 0,
                "VARIABLE should be 'variable'");
    TEST_ASSERT(strcmp(symbol_kind_to_string(SYMBOL_FUNCTION), "function") == 0,
                "FUNCTION should be 'function'");
    TEST_ASSERT(strcmp(symbol_kind_to_string(SYMBOL_STRUCT), "struct") == 0,
                "STRUCT should be 'struct'");
}

static void test_scope_type_to_string(void) {
    TEST_ASSERT(strcmp(scope_type_to_string(SCOPE_GLOBAL), "global") == 0,
                "GLOBAL should be 'global'");
    TEST_ASSERT(strcmp(scope_type_to_string(SCOPE_FUNCTION), "function") == 0,
                "FUNCTION should be 'function'");
    TEST_ASSERT(strcmp(scope_type_to_string(SCOPE_BLOCK), "block") == 0,
                "BLOCK should be 'block'");
}

static void test_scope_symbol_count(void) {
    SymbolTable* table = symbol_table_create();
    SourceLocation const loc = source_location_create("test.vj", 1, 1, 0);

    TEST_ASSERT(scope_symbol_count(symbol_table_current_scope(table)) == 0,
                "initial scope should have 0 symbols");
    
    symbol_table_define(table, "a", SYMBOL_VARIABLE, SYMBOL_FLAG_NONE, loc);
    symbol_table_define(table, "b", SYMBOL_VARIABLE, SYMBOL_FLAG_NONE, loc);
    symbol_table_define(table, "c", SYMBOL_FUNCTION, SYMBOL_FLAG_NONE, loc);
    
    TEST_ASSERT(scope_symbol_count(symbol_table_current_scope(table)) == 3,
                "scope should have 3 symbols");
    
    symbol_table_destroy(table);
}

static void test_source_location(void) {
    SourceLocation const loc = source_location_create("test.vj", 10, 5, 100);

    TEST_ASSERT(strcmp(loc.filename, "test.vj") == 0, "filename should match");
    TEST_ASSERT(loc.line == 10, "line should be 10");
    TEST_ASSERT(loc.column == 5, "column should be 5");
    TEST_ASSERT(loc.offset == 100, "offset should be 100");
}

// ============================================================================
// Complex Scenario Tests
// ============================================================================

static void test_realistic_function_scenario_scope(
    SymbolTable* table, SourceLocation loc);

static void test_realistic_function_scenario(void) {
    SymbolTable* table = symbol_table_create();
    SourceLocation const loc = source_location_create("example.vj", 1, 1, 0);

    // Define a function in global scope
    Symbol const* func =
        symbol_table_define(table, "calculate", SYMBOL_FUNCTION, SYMBOL_FLAG_EXPORTED, loc);
    TEST_ASSERT(func != nullptr, "should define function");
    
    // Enter function scope
    symbol_table_enter_scope(table, SCOPE_FUNCTION, "calculate");
    
    // Define parameters
    Symbol const* param_x =
        symbol_table_define(table, "x", SYMBOL_PARAMETER, SYMBOL_FLAG_NONE, loc);
    Symbol const* param_y =
        symbol_table_define(table, "y", SYMBOL_PARAMETER, SYMBOL_FLAG_NONE, loc);
    TEST_ASSERT(param_x != nullptr && param_y != nullptr, "should define parameters");
    TEST_ASSERT(param_x->index == 0, "first param should have index 0");
    TEST_ASSERT(param_y->index == 1, "second param should have index 1");
    
    // Define local variable
    Symbol* result = symbol_table_define(table, "result", SYMBOL_VARIABLE, 
                                          SYMBOL_FLAG_MUTABLE, loc);
    symbol_mark_initialized(result);
    
    test_realistic_function_scenario_scope(table, loc);

    symbol_table_destroy(table);
}

static void test_realistic_function_scenario_scope(
    SymbolTable* table, SourceLocation loc) {
    // Enter if block
    symbol_table_enter_scope(table, SCOPE_BLOCK, nullptr);
    Symbol const* temp = symbol_table_define(table, "temp", SYMBOL_VARIABLE, SYMBOL_FLAG_NONE, loc);
    TEST_ASSERT(temp->scope_depth == 2, "temp should be at depth 2");
    
    // Can still access outer variables
    TEST_ASSERT(symbol_table_lookup(table, "x") != nullptr, "should access param x");
    TEST_ASSERT(symbol_table_lookup(table, "result") != nullptr, "should access local result");
    TEST_ASSERT(symbol_table_lookup(table, "calculate") != nullptr, "should access function");
    
    symbol_table_exit_scope(table);
    symbol_table_exit_scope(table);
    
    // Back at global scope
    TEST_ASSERT(symbol_table_lookup(table, "temp") == nullptr, "temp should not be visible");
    TEST_ASSERT(symbol_table_lookup(table, "result") == nullptr, "result should not be visible");
    TEST_ASSERT(symbol_table_lookup(table, "calculate") != nullptr, "function should be visible");
    
}

static void test_local_count_tracking(void) {
    SymbolTable* table = symbol_table_create();
    SourceLocation const loc = source_location_create("test.vj", 1, 1, 0);

    symbol_table_enter_scope(table, SCOPE_FUNCTION, "test");
    
    // Parameters and variables increment local_count
    symbol_table_define(table, "param1", SYMBOL_PARAMETER, SYMBOL_FLAG_NONE, loc);
    symbol_table_define(table, "param2", SYMBOL_PARAMETER, SYMBOL_FLAG_NONE, loc);
    symbol_table_define(table, "local1", SYMBOL_VARIABLE, SYMBOL_FLAG_NONE, loc);
    
    // Functions don't increment local_count
    symbol_table_define(table, "nestedFunc", SYMBOL_FUNCTION, SYMBOL_FLAG_NONE, loc);

    Scope const* func_scope = symbol_table_current_scope(table);
    TEST_ASSERT(func_scope->local_count == 3, "should have 3 locals (2 params + 1 var)");
    
    symbol_table_destroy(table);
}

// ============================================================================
// Main
// ============================================================================

static void run_symbol_table_basic_tests(void) {
    // Basic creation tests
    TEST_RUN(test_symbol_table_create);
    TEST_RUN(test_symbol_table_destroy_null);
}

static void run_symbol_definition_tests(void) {
    // Symbol definition tests
    TEST_RUN(test_define_single_symbol);
    TEST_RUN(test_define_symbol_initializes_link_name_null);
    TEST_RUN(test_clone_retains_compiler_host_identity);
    TEST_RUN(test_builtin_rebinding_clears_provenance);
    TEST_RUN(test_declaring_scope_identity_and_clone);
    TEST_RUN(test_define_multiple_symbols);
    TEST_RUN(test_define_duplicate_symbol);
}

static void run_symbol_lookup_tests(void) {
    // Symbol lookup tests
    TEST_RUN(test_lookup_existing_symbol);
    TEST_RUN(test_const_lookup_retains_identity_and_shadowing);
    TEST_RUN(test_lookup_nonexistent_symbol);
    TEST_RUN(test_has_symbol);
}

static void run_symbol_table_scope_tests(void) {
    // Scope tests
    TEST_RUN(test_enter_exit_scope);
    TEST_RUN(test_nested_scope_lookup);
    TEST_RUN(test_shadowing);
    
    // Symbol flags tests
    TEST_RUN(test_symbol_flags);
    
    // Find enclosing scope tests
    TEST_RUN(test_find_enclosing_scope);
}

static void run_symbol_table_utility_tests(void) {
    // Iteration tests
    TEST_RUN(test_scope_foreach);
    TEST_RUN(test_symbol_table_foreach);
}

static void run_symbol_metadata_tests(void) {
    // Utility tests
    TEST_RUN(test_symbol_kind_to_string);
    TEST_RUN(test_scope_type_to_string);
    TEST_RUN(test_scope_symbol_count);
    TEST_RUN(test_source_location);
}

static void run_symbol_scenario_tests(void) {
    // Complex scenario tests
    TEST_RUN(test_realistic_function_scenario);
    TEST_RUN(test_local_count_tracking);
}

int main(void) {
    TEST_BEGIN();
    run_symbol_table_basic_tests();
    run_symbol_definition_tests();
    run_symbol_lookup_tests();
    run_symbol_table_scope_tests();
    run_symbol_table_utility_tests();
    run_symbol_metadata_tests();
    run_symbol_scenario_tests();
    
    TEST_END();
}

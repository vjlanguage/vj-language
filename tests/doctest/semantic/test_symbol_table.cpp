// Symbol table tests for vjlanguage
#include "doctest/doctest.h"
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

TEST_CASE("test_symbol_table_create") {
    SymbolTable* table = symbol_table_create();
    CHECK_MESSAGE((table != nullptr), "symbol_table_create should return non-null");
    CHECK_MESSAGE((symbol_table_current_scope(table) != nullptr), "should have current scope");
    CHECK_MESSAGE((symbol_table_global_scope(table) != nullptr), "should have global scope");
    CHECK_MESSAGE((symbol_table_current_scope(table) == symbol_table_global_scope(table)),
                "current scope should be global scope initially");
    CHECK_MESSAGE((symbol_table_depth(table) == 0), "initial depth should be 0");
    symbol_table_destroy(table);
}

TEST_CASE("test_symbol_table_destroy_null") {
    // Should not crash
    symbol_table_destroy(nullptr);
}

// ============================================================================
// Symbol Definition Tests
// ============================================================================

TEST_CASE("test_define_single_symbol") {
    SymbolTable* table = symbol_table_create();
    SourceLocation const loc = source_location_create("test.vj", 1, 1, 0);

    Symbol const* sym = symbol_table_define(table, "x", SYMBOL_VARIABLE, SYMBOL_FLAG_NONE, loc);
    CHECK_MESSAGE((sym != nullptr), "should define symbol successfully");
    CHECK_MESSAGE((strcmp(sym->name, "x") == 0), "symbol name should be 'x'");
    CHECK_MESSAGE((sym->kind == SYMBOL_VARIABLE), "symbol kind should be VARIABLE");
    CHECK_MESSAGE((sym->scope_depth == 0), "symbol should be at depth 0");
    
    symbol_table_destroy(table);
}

TEST_CASE("test_define_symbol_initializes_link_name_null") {
    SymbolTable* table = symbol_table_create();
    SourceLocation const loc = source_location_create("test.vj", 1, 1, 0);

    Symbol const* sym =
        symbol_table_define(table, "handlerAlias", SYMBOL_FUNCTION, SYMBOL_FLAG_IMPORTED, loc);
    CHECK_MESSAGE((sym != nullptr), "should define imported symbol successfully");
    CHECK_MESSAGE((sym->link_name == nullptr), "new symbols should start with null link_name");
    CHECK_MESSAGE((sym->definition_owner == nullptr),
                "unbound symbols must start without a defining module");
    CHECK_MESSAGE((sym->compiler_host_identity == 0),
                "ordinary imported symbols must not acquire compiler host identity");

    symbol_table_destroy(table);
}

TEST_CASE("test_clone_retains_compiler_host_identity") {
    SymbolTable* table = symbol_table_create();
    SourceLocation const loc = source_location_create("<builtin>", 0, 0, 0);
    Symbol* host = symbol_table_define(table, "compilerHost", SYMBOL_FUNCTION,
                                     SYMBOL_FLAG_BUILTIN, loc);
    CHECK_MESSAGE((host != nullptr), "compiler host symbol should be defined");
    host->compiler_host_identity = 1;
    VJModule owner = {};
    host->definition_owner = &owner;
    SymbolTable* clone = symbol_table_clone_for_worker(table);
    CHECK_MESSAGE((clone != nullptr), "symbol table clone should succeed");
    const Symbol* copied = symbol_table_lookup(clone, "compilerHost");
    CHECK_MESSAGE((copied && copied->compiler_host_identity == 1),
                "cloning must preserve the compiler host capability identity");
    CHECK_MESSAGE((copied && copied->definition_owner == &owner),
                "cloning must preserve the borrowed defining module identity");
    symbol_table_destroy(clone);
    symbol_table_destroy(table);
}

TEST_CASE("test_builtin_rebinding_clears_provenance") {
    SymbolTable* table = symbol_table_create();
    SourceLocation const loc = source_location_create("user.vj", 1, 1, 0);
    Symbol* symbol = symbol_table_define(table, "host", SYMBOL_FUNCTION,
                                        SYMBOL_FLAG_BUILTIN, loc);
    CHECK_MESSAGE((symbol != nullptr), "builtin should be defined");
    const char* name = symbol->name;
    const uint32_t index = symbol->index;
    symbol->compiler_host_identity = 8;
    VJModule owner = {};
    symbol->definition_owner = &owner;
    symbol->module_path = "std.io";
    symbol->link_name = "std.io::host";
    vj::semantic::symbol_rebind_builtin(symbol, SYMBOL_FUNCTION, SYMBOL_FLAG_NONE, loc);
    CHECK_MESSAGE((symbol->compiler_host_identity == 0 && symbol->module_path == nullptr &&
                    symbol->link_name == nullptr && symbol->definition_owner == nullptr &&
                    symbol->flags == SYMBOL_FLAG_NONE),
                "source ownership must clear builtin capability and linkage");
    CHECK_MESSAGE((symbol->name == name && symbol->index == index &&
                    symbol_table_lookup(table, "host") == symbol),
                "rebinding must retain the canonical table entry");
    symbol_table_destroy(table);
}

TEST_CASE("test_declaring_scope_identity_and_clone") {
    SymbolTable* table = symbol_table_create();
    SourceLocation const loc = source_location_create("scope.vj", 1, 1, 0);
    Scope* firstScope = symbol_table_enter_scope(table, SCOPE_FUNCTION, "first");
    Symbol* first = symbol_table_define(table, "value", SYMBOL_PARAMETER, 0, loc);
    Symbol* function = symbol_table_define(table, "callback", SYMBOL_FUNCTION, 0, loc);
    Symbol* overload = symbol_table_define_overload(table, "callback", 0, loc);
    CHECK_MESSAGE((first && function && overload), "definitions must succeed");
    CHECK_MESSAGE((first->declaring_scope == firstScope &&
                    overload->declaring_scope == firstScope),
                "parameters and overloads must identify their actual scope");
    symbol_table_exit_scope(table);
    Scope* secondScope = symbol_table_enter_scope(table, SCOPE_FUNCTION, "second");
    Symbol* second = symbol_table_define(table, "value", SYMBOL_PARAMETER, 0, loc);
    CHECK_MESSAGE((second && first->scope_depth == second->scope_depth &&
                    first->declaring_scope != second->declaring_scope &&
                    second->declaring_scope == secondScope),
                "sibling scopes with equal depth must retain distinct identities");
    symbol_table_exit_scope(table);
    SymbolTable* clone = symbol_table_clone_for_worker(table);
    CHECK_MESSAGE((clone != nullptr), "worker clone must succeed");
    Scope* copiedScope = clone->global_scope->children;
    Symbol* copied = symbol_table_lookup_in_scope(copiedScope, "value");
    Symbol* copiedFunction = symbol_table_lookup_in_scope(copiedScope, "callback");
    CHECK_MESSAGE((copied && copied->declaring_scope == copiedScope &&
                    copiedScope != firstScope),
                "cloned declarations must belong to the destination scope");
    CHECK_MESSAGE((copiedFunction && copiedFunction->overload_next &&
                    copiedFunction->overload_next->declaring_scope == copiedScope),
                "cloned overloads must also belong to the destination scope");
    symbol_table_destroy(table);
    CHECK_MESSAGE((copied->declaring_scope == copiedScope),
                "destination scope identity must survive source destruction");
    symbol_table_destroy(clone);
}

TEST_CASE("test_define_multiple_symbols") {
    SymbolTable* table = symbol_table_create();
    SourceLocation const loc = source_location_create("test.vj", 1, 1, 0);

    Symbol const* x = symbol_table_define(table, "x", SYMBOL_VARIABLE, SYMBOL_FLAG_NONE, loc);
    Symbol const* y = symbol_table_define(table, "y", SYMBOL_VARIABLE, SYMBOL_FLAG_MUTABLE, loc);
    Symbol const* add = symbol_table_define(table, "add", SYMBOL_FUNCTION, SYMBOL_FLAG_NONE, loc);

    CHECK_MESSAGE((x != nullptr), "should define x");
    CHECK_MESSAGE((y != nullptr), "should define y");
    CHECK_MESSAGE((add != nullptr), "should define add");
    
    CHECK_MESSAGE((symbol_has_flags(y, SYMBOL_FLAG_MUTABLE)), "y should be mutable");
    CHECK_MESSAGE((!symbol_has_flags(x, SYMBOL_FLAG_MUTABLE)), "x should not be mutable");
    
    symbol_table_destroy(table);
}

TEST_CASE("test_define_duplicate_symbol") {
    SymbolTable* table = symbol_table_create();
    SourceLocation const loc = source_location_create("test.vj", 1, 1, 0);

    Symbol const* first = symbol_table_define(table, "x", SYMBOL_VARIABLE, SYMBOL_FLAG_NONE, loc);
    Symbol const* second = symbol_table_define(table, "x", SYMBOL_VARIABLE, SYMBOL_FLAG_NONE, loc);

    CHECK_MESSAGE((first != nullptr), "first definition should succeed");
    CHECK_MESSAGE((second == nullptr), "duplicate definition should return nullptr");
    
    symbol_table_destroy(table);
}

// ============================================================================
// Symbol Lookup Tests
// ============================================================================

TEST_CASE("test_lookup_existing_symbol") {
    SymbolTable* table = symbol_table_create();
    SourceLocation const loc = source_location_create("test.vj", 1, 1, 0);

    symbol_table_define(table, "foo", SYMBOL_FUNCTION, SYMBOL_FLAG_NONE, loc);

    Symbol const* found = symbol_table_lookup(table, "foo");
    CHECK_MESSAGE((found != nullptr), "should find existing symbol");
    CHECK_MESSAGE((strcmp(found->name, "foo") == 0), "found symbol should have correct name");
    CHECK_MESSAGE((found->kind == SYMBOL_FUNCTION), "found symbol should have correct kind");
    
    symbol_table_destroy(table);
}

TEST_CASE("test_const_lookup_retains_identity_and_shadowing") {
    auto* table = symbol_table_create();
    CHECK_MESSAGE((table != nullptr), "table should be created");
    const auto location = source_location_create("lookup.vj", 1, 1, 0);
    auto* outer = symbol_table_define(table, "value", SYMBOL_VARIABLE,
                                      SYMBOL_FLAG_INITIALIZED, location);
    CHECK_MESSAGE((outer != nullptr), "outer declaration should be defined");
    unsigned char snapshot[sizeof(Symbol)];
    std::memcpy(snapshot, outer, sizeof(Symbol));
    const SymbolTable* read = table;
    const Scope* global = table->global_scope;
    CHECK_MESSAGE((symbol_table_lookup(read, "value") == outer),
                "read lookup must retain canonical declaration identity");
    CHECK_MESSAGE((symbol_table_lookup_local(read, "value") == outer),
                "read local lookup must retain canonical declaration identity");
    CHECK_MESSAGE((symbol_table_lookup_in_scope(global, "value") == outer),
                "read scope lookup must retain canonical declaration identity");
    CHECK_MESSAGE((symbol_table_enter_scope(table, SCOPE_BLOCK, "candidate") != nullptr),
                "candidate lexical scope should be created");
    CHECK_MESSAGE((symbol_table_lookup(read, "value") == outer),
                "read lookup must search enclosing lexical scopes");
    CHECK_MESSAGE((symbol_table_lookup_local(read, "value") == nullptr),
                "local lookup must not borrow enclosing declarations");
    auto* inner = symbol_table_define(table, "value", SYMBOL_VARIABLE,
                                      SYMBOL_FLAG_NONE, location);
    CHECK_MESSAGE((inner != nullptr && inner != outer), "shadow must be a new declaration");
    CHECK_MESSAGE((symbol_table_lookup(read, "value") == inner),
                "read lookup must honor lexical shadowing");
    CHECK_MESSAGE((vj::semantic::symbol_table_lookup(read, "value") == inner),
                "namespace and public lookup must agree");
    CHECK_MESSAGE((symbol_table_lookup_in_scope(global, "value") == outer),
                "direct global lookup must retain the outer identity");
    CHECK_MESSAGE((symbol_table_lookup(read, "missing") == nullptr),
                "missing read lookup must not define a declaration");
    symbol_table_exit_scope(table);
    CHECK_MESSAGE((symbol_table_lookup(read, "value") == outer),
                "leaving the scope must expose the original declaration");
    CHECK_MESSAGE((std::memcmp(outer, snapshot, sizeof(Symbol)) == 0),
                "read resolution must not modify accepted declaration metadata");
    symbol_table_destroy(table);
}

TEST_CASE("test_lookup_nonexistent_symbol") {
    SymbolTable* table = symbol_table_create();

    Symbol const* found = symbol_table_lookup(table, "nonexistent");
    CHECK_MESSAGE((found == nullptr), "should not find nonexistent symbol");
    
    symbol_table_destroy(table);
}

TEST_CASE("test_has_symbol") {
    SymbolTable* table = symbol_table_create();
    SourceLocation const loc = source_location_create("test.vj", 1, 1, 0);

    symbol_table_define(table, "exists", SYMBOL_VARIABLE, SYMBOL_FLAG_NONE, loc);
    
    CHECK_MESSAGE((symbol_table_has(table, "exists")), "should have 'exists'");
    CHECK_MESSAGE((!symbol_table_has(table, "missing")), "should not have 'missing'");
    
    symbol_table_destroy(table);
}

// ============================================================================
// Scope Tests
// ============================================================================

TEST_CASE("test_enter_exit_scope") {
    SymbolTable* table = symbol_table_create();
    
    CHECK_MESSAGE((symbol_table_depth(table) == 0), "initial depth should be 0");

    Scope const* func_scope = symbol_table_enter_scope(table, SCOPE_FUNCTION, "myFunc");
    CHECK_MESSAGE((func_scope != nullptr), "should create function scope");
    CHECK_MESSAGE((symbol_table_depth(table) == 1), "depth should be 1 after entering scope");
    CHECK_MESSAGE((symbol_table_current_scope(table) == func_scope), "current scope should be function scope");

    Scope const* block_scope = symbol_table_enter_scope(table, SCOPE_BLOCK, nullptr);
    CHECK_MESSAGE((block_scope != nullptr), "should create block scope");
    CHECK_MESSAGE((symbol_table_depth(table) == 2), "depth should be 2");
    
    symbol_table_exit_scope(table);
    CHECK_MESSAGE((symbol_table_depth(table) == 1), "depth should be 1 after exit");
    CHECK_MESSAGE((symbol_table_current_scope(table) == func_scope), "should return to function scope");
    
    symbol_table_exit_scope(table);
    CHECK_MESSAGE((symbol_table_depth(table) == 0), "depth should be 0");
    CHECK_MESSAGE((symbol_table_current_scope(table) == symbol_table_global_scope(table)),
                "should return to global scope");
    
    symbol_table_destroy(table);
}

TEST_CASE("test_nested_scope_lookup") {
    SymbolTable* table = symbol_table_create();
    SourceLocation const loc = source_location_create("test.vj", 1, 1, 0);

    // Define global variable
    symbol_table_define(table, "global_var", SYMBOL_VARIABLE, SYMBOL_FLAG_NONE, loc);
    
    // Enter function scope
    symbol_table_enter_scope(table, SCOPE_FUNCTION, "myFunc");
    symbol_table_define(table, "local_var", SYMBOL_VARIABLE, SYMBOL_FLAG_NONE, loc);
    
    // Should find local variable
    Symbol const* local = symbol_table_lookup(table, "local_var");
    CHECK_MESSAGE((local != nullptr), "should find local variable");
    CHECK_MESSAGE((local->scope_depth == 1), "local should be at depth 1");
    
    // Should find global variable through scope chain
    Symbol const* global = symbol_table_lookup(table, "global_var");
    CHECK_MESSAGE((global != nullptr), "should find global variable from nested scope");
    CHECK_MESSAGE((global->scope_depth == 0), "global should be at depth 0");
    
    // lookup_local should only find local
    CHECK_MESSAGE((symbol_table_lookup_local(table, "local_var") != nullptr), 
                "lookup_local should find local_var");
    CHECK_MESSAGE((symbol_table_lookup_local(table, "global_var") == nullptr),
                "lookup_local should not find global_var");
    
    symbol_table_exit_scope(table);
    
    // After exiting, local should not be visible
    CHECK_MESSAGE((symbol_table_lookup(table, "local_var") == nullptr),
                "local_var should not be visible after exiting scope");
    CHECK_MESSAGE((symbol_table_lookup(table, "global_var") != nullptr),
                "global_var should still be visible");
    
    symbol_table_destroy(table);
}

TEST_CASE("test_shadowing") {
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
    CHECK_MESSAGE((found != nullptr), "should find x");
    CHECK_MESSAGE((found->index == 200), "should find local x, not global");
    CHECK_MESSAGE((symbol_has_flags(found, SYMBOL_FLAG_MUTABLE)), "local x should be mutable");
    
    symbol_table_exit_scope(table);
    
    // After exit, should find global x
    found = symbol_table_lookup(table, "x");
    CHECK_MESSAGE((found != nullptr), "should find x");
    CHECK_MESSAGE((found->index == 100), "should find global x after exiting");
    
    symbol_table_destroy(table);
}

// ============================================================================
// Symbol Flags Tests
// ============================================================================

TEST_CASE("test_symbol_flags") {
    SymbolTable* table = symbol_table_create();
    SourceLocation const loc = source_location_create("test.vj", 1, 1, 0);

    Symbol* sym = symbol_table_define(table, "x", SYMBOL_VARIABLE, SYMBOL_FLAG_NONE, loc);
    
    CHECK_MESSAGE((!symbol_has_flags(sym, SYMBOL_FLAG_INITIALIZED)), "should not be initialized");
    
    symbol_mark_initialized(sym);
    CHECK_MESSAGE((symbol_has_flags(sym, SYMBOL_FLAG_INITIALIZED)), "should be initialized");
    
    // Test adding multiple flags
    symbol_add_flags(sym, SYMBOL_FLAG_EXPORTED | SYMBOL_FLAG_MUTABLE);
    CHECK_MESSAGE((symbol_has_flags(sym, SYMBOL_FLAG_EXPORTED)), "should be exported");
    CHECK_MESSAGE((symbol_has_flags(sym, SYMBOL_FLAG_MUTABLE)), "should be mutable");
    
    // Test removing flags
    symbol_remove_flags(sym, SYMBOL_FLAG_MUTABLE);
    CHECK_MESSAGE((!symbol_has_flags(sym, SYMBOL_FLAG_MUTABLE)), "should not be mutable after removal");
    CHECK_MESSAGE((symbol_has_flags(sym, SYMBOL_FLAG_EXPORTED)), "exported should still be set");
    
    symbol_table_destroy(table);
}

// ============================================================================
// Find Enclosing Scope Tests
// ============================================================================

TEST_CASE("test_find_enclosing_scope") {
    SymbolTable* table = symbol_table_create();
    
    // Enter function scope
    Scope const* func = symbol_table_enter_scope(table, SCOPE_FUNCTION, "myFunc");

    // Enter block scope
    symbol_table_enter_scope(table, SCOPE_BLOCK, nullptr);
    
    // Enter another block
    symbol_table_enter_scope(table, SCOPE_BLOCK, nullptr);
    
    // Find enclosing function scope
    Scope const* found_func = symbol_table_find_enclosing_scope(table, SCOPE_FUNCTION);
    CHECK_MESSAGE((found_func == func), "should find the enclosing function scope");
    
    // Find enclosing global scope
    Scope const* found_global = symbol_table_find_enclosing_scope(table, SCOPE_GLOBAL);
    CHECK_MESSAGE((found_global == symbol_table_global_scope(table)), 
                "should find the global scope");
    
    // Try to find a scope type that doesn't exist in chain
    Scope const* found_struct = symbol_table_find_enclosing_scope(table, SCOPE_STRUCT);
    CHECK_MESSAGE((found_struct == nullptr), "should not find struct scope");
    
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

TEST_CASE("test_scope_foreach") {
    SymbolTable* table = symbol_table_create();
    SourceLocation const loc = source_location_create("test.vj", 1, 1, 0);

    symbol_table_define(table, "x", SYMBOL_VARIABLE, SYMBOL_FLAG_NONE, loc);
    symbol_table_define(table, "y", SYMBOL_VARIABLE, SYMBOL_FLAG_NONE, loc);
    
    IterTestData data = {0, false, false};
    scope_foreach(symbol_table_current_scope(table), count_symbols, &data);
    
    CHECK_MESSAGE((data.count == 2), "should count 2 symbols");
    CHECK_MESSAGE((data.found_x), "should find x");
    CHECK_MESSAGE((data.found_y), "should find y");
    
    symbol_table_destroy(table);
}

TEST_CASE("test_symbol_table_foreach") {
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
    CHECK_MESSAGE((data.count == 2), "should count symbols from scope chain");
    
    symbol_table_destroy(table);
}

// ============================================================================
// Utility Tests
// ============================================================================

TEST_CASE("test_symbol_kind_to_string") {
    CHECK_MESSAGE((strcmp(symbol_kind_to_string(SYMBOL_VARIABLE), "variable") == 0),
                "VARIABLE should be 'variable'");
    CHECK_MESSAGE((strcmp(symbol_kind_to_string(SYMBOL_FUNCTION), "function") == 0),
                "FUNCTION should be 'function'");
    CHECK_MESSAGE((strcmp(symbol_kind_to_string(SYMBOL_STRUCT), "struct") == 0),
                "STRUCT should be 'struct'");
}

TEST_CASE("test_scope_type_to_string") {
    CHECK_MESSAGE((strcmp(scope_type_to_string(SCOPE_GLOBAL), "global") == 0),
                "GLOBAL should be 'global'");
    CHECK_MESSAGE((strcmp(scope_type_to_string(SCOPE_FUNCTION), "function") == 0),
                "FUNCTION should be 'function'");
    CHECK_MESSAGE((strcmp(scope_type_to_string(SCOPE_BLOCK), "block") == 0),
                "BLOCK should be 'block'");
}

TEST_CASE("test_scope_symbol_count") {
    SymbolTable* table = symbol_table_create();
    SourceLocation const loc = source_location_create("test.vj", 1, 1, 0);

    CHECK_MESSAGE((scope_symbol_count(symbol_table_current_scope(table)) == 0),
                "initial scope should have 0 symbols");
    
    symbol_table_define(table, "a", SYMBOL_VARIABLE, SYMBOL_FLAG_NONE, loc);
    symbol_table_define(table, "b", SYMBOL_VARIABLE, SYMBOL_FLAG_NONE, loc);
    symbol_table_define(table, "c", SYMBOL_FUNCTION, SYMBOL_FLAG_NONE, loc);
    
    CHECK_MESSAGE((scope_symbol_count(symbol_table_current_scope(table)) == 3),
                "scope should have 3 symbols");
    
    symbol_table_destroy(table);
}

TEST_CASE("test_source_location") {
    SourceLocation const loc = source_location_create("test.vj", 10, 5, 100);

    CHECK_MESSAGE((strcmp(loc.filename, "test.vj") == 0), "filename should match");
    CHECK_MESSAGE((loc.line == 10), "line should be 10");
    CHECK_MESSAGE((loc.column == 5), "column should be 5");
    CHECK_MESSAGE((loc.offset == 100), "offset should be 100");
}

// ============================================================================
// Complex Scenario Tests
// ============================================================================

static void test_realistic_function_scenario_scope(
    SymbolTable* table, SourceLocation loc);

TEST_CASE("test_realistic_function_scenario") {
    SymbolTable* table = symbol_table_create();
    SourceLocation const loc = source_location_create("example.vj", 1, 1, 0);

    // Define a function in global scope
    Symbol const* func =
        symbol_table_define(table, "calculate", SYMBOL_FUNCTION, SYMBOL_FLAG_EXPORTED, loc);
    CHECK_MESSAGE((func != nullptr), "should define function");
    
    // Enter function scope
    symbol_table_enter_scope(table, SCOPE_FUNCTION, "calculate");
    
    // Define parameters
    Symbol const* param_x =
        symbol_table_define(table, "x", SYMBOL_PARAMETER, SYMBOL_FLAG_NONE, loc);
    Symbol const* param_y =
        symbol_table_define(table, "y", SYMBOL_PARAMETER, SYMBOL_FLAG_NONE, loc);
    CHECK_MESSAGE((param_x != nullptr && param_y != nullptr), "should define parameters");
    CHECK_MESSAGE((param_x->index == 0), "first param should have index 0");
    CHECK_MESSAGE((param_y->index == 1), "second param should have index 1");
    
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
    CHECK_MESSAGE((temp->scope_depth == 2), "temp should be at depth 2");
    
    // Can still access outer variables
    CHECK_MESSAGE((symbol_table_lookup(table, "x") != nullptr), "should access param x");
    CHECK_MESSAGE((symbol_table_lookup(table, "result") != nullptr), "should access local result");
    CHECK_MESSAGE((symbol_table_lookup(table, "calculate") != nullptr), "should access function");
    
    symbol_table_exit_scope(table);
    symbol_table_exit_scope(table);
    
    // Back at global scope
    CHECK_MESSAGE((symbol_table_lookup(table, "temp") == nullptr), "temp should not be visible");
    CHECK_MESSAGE((symbol_table_lookup(table, "result") == nullptr), "result should not be visible");
    CHECK_MESSAGE((symbol_table_lookup(table, "calculate") != nullptr), "function should be visible");
    
}

TEST_CASE("test_local_count_tracking") {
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
    CHECK_MESSAGE((func_scope->local_count == 3), "should have 3 locals (2 params + 1 var)");
    
    symbol_table_destroy(table);
}


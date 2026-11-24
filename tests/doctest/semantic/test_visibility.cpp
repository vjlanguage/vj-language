/**
 * @file test_visibility.cpp
 * @brief Tests for visibility enforcement in semantic analysis
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 */

#include "doctest/doctest.h"

#include "vj/scope.hpp"
#include "vj/symbol_table.hpp"
#include "vj/resolver.hpp"
#include "vj/arena.hpp"
#include "vj/type.hpp"


#include <cstring>

using enum Visibility;

namespace {

// Test helper: create a test symbol with visibility
Symbol* create_test_symbol(SymbolTable* table, const char* name, SymbolKind kind, Visibility vis,
                           const char* vis_path, const char* mod_path) {
    SourceLocation const loc = source_location_create("test.vj", 1, 1, 0);
    Symbol* sym = symbol_table_define(table, name, kind, SYMBOL_FLAG_NONE, loc);
    if (sym) {
        symbol_set_visibility(sym, vis, vis_path, mod_path);
    }
    return sym;
}

TEST_CASE("public visibility is available from other modules") {
    Arena arena;
    arena_init(&arena, 4096);
    SymbolTable* table = symbol_table_create();
    TypeContext* types = nullptr;
    Resolver resolver;
    resolver_init(&resolver, table, types, &arena);
    // Create a public symbol in module "crate::foo"
    Symbol const* sym = create_test_symbol(table, "pub_func", SYMBOL_FUNCTION, VISIBILITY_PUBLIC,
                                           nullptr, "crate::foo");
    // Test access from different module
    resolver_set_current_module(&resolver, "crate::bar");
    resolver_set_crate_name(&resolver, "crate");
    bool const accessible = resolver_check_visibility(&resolver, sym);
    REQUIRE_MESSAGE(accessible, "Public symbol should be accessible from anywhere");

    symbol_table_destroy(table);
    arena_destroy_contents(&arena);
}

TEST_CASE("private visibility is limited to its defining module") {
    Arena arena;
    arena_init(&arena, 4096);

    SymbolTable* table = symbol_table_create();
    TypeContext* types = nullptr;
    Resolver resolver;
    resolver_init(&resolver, table, types, &arena);

    // Create a private symbol in module "crate::foo"
    Symbol const* sym = create_test_symbol(table, "priv_func", SYMBOL_FUNCTION, VISIBILITY_PRIVATE,
                                           nullptr, "crate::foo");

    // Test access from same module (should work)
    resolver_set_current_module(&resolver, "crate::foo");
    resolver_set_crate_name(&resolver, "crate");

    bool accessible = resolver_check_visibility(&resolver, sym);
    REQUIRE_MESSAGE(accessible, "Private symbol should be accessible from same module");

    // Test access from different module (should fail)
    resolver_set_current_module(&resolver, "crate::bar");

    accessible = resolver_check_visibility(&resolver, sym);
    REQUIRE_MESSAGE(!accessible, "Private symbol should NOT be accessible from different module");

    symbol_table_destroy(table);
    arena_destroy_contents(&arena);
}

TEST_CASE("crate visibility follows crate boundaries") {
    Arena arena;
    arena_init(&arena, 4096);

    SymbolTable* table = symbol_table_create();
    TypeContext* types = nullptr;
    Resolver resolver;
    resolver_init(&resolver, table, types, &arena);

    // Create a crate-visible symbol in "crate::foo"
    Symbol const* sym = create_test_symbol(table, "crate_func", SYMBOL_FUNCTION, VISIBILITY_CRATE,
                                           nullptr, "crate::foo");

    resolver_set_crate_name(&resolver, "crate");

    // Test access from different module in same crate (should work)
    resolver_set_current_module(&resolver, "crate::bar");
    bool accessible = resolver_check_visibility(&resolver, sym);
    REQUIRE_MESSAGE(accessible, "Crate-visible symbol should be accessible within same crate");

    // Test access from nested module in same crate (should work)
    resolver_set_current_module(&resolver, "crate::foo::nested");
    accessible = resolver_check_visibility(&resolver, sym);
    REQUIRE_MESSAGE(accessible, "Crate-visible symbol should be accessible from nested modules in same crate");

    // Test access from different crate (should fail - but we simulate with different prefix)
    resolver_set_current_module(&resolver, "other_crate::module");
    accessible = resolver_check_visibility(&resolver, sym);
    REQUIRE_MESSAGE(!accessible, "Crate-visible symbol should NOT be accessible from different crate");

    symbol_table_destroy(table);
    arena_destroy_contents(&arena);
}

TEST_CASE("super visibility follows the parent module") {
    Arena arena;
    arena_init(&arena, 4096);

    SymbolTable* table = symbol_table_create();
    TypeContext* types = nullptr;
    Resolver resolver;
    resolver_init(&resolver, table, types, &arena);

    // Create a super-visible symbol in "crate::foo::bar"
    Symbol const* sym = create_test_symbol(table, "super_func", SYMBOL_FUNCTION, VISIBILITY_SUPER,
                                           nullptr, "crate::foo::bar");

    resolver_set_crate_name(&resolver, "crate");

    // Test access from parent module (should work)
    resolver_set_current_module(&resolver, "crate::foo");
    bool accessible = resolver_check_visibility(&resolver, sym);
    REQUIRE_MESSAGE(accessible, "Super-visible symbol should be accessible from parent module");

    // Test access from sibling module (should work - same parent)
    resolver_set_current_module(&resolver, "crate::foo::baz");
    accessible = resolver_check_visibility(&resolver, sym);
    REQUIRE_MESSAGE(accessible, "Super-visible symbol should be accessible from sibling module");

    // Test access from unrelated module (should fail)
    resolver_set_current_module(&resolver, "crate::other");
    accessible = resolver_check_visibility(&resolver, sym);
    REQUIRE_MESSAGE(!accessible, "Super-visible symbol should NOT be accessible from unrelated module");

    symbol_table_destroy(table);
    arena_destroy_contents(&arena);
}

TEST_CASE("module visibility follows its configured path") {
    Arena arena;
    arena_init(&arena, 4096);

    SymbolTable* table = symbol_table_create();
    TypeContext* types = nullptr;
    Resolver resolver;
    resolver_init(&resolver, table, types, &arena);

    // Create a module-path-visible symbol visible to "crate::foo"
    Symbol const* sym = create_test_symbol(table, "restricted_func", SYMBOL_FUNCTION,
                                           VISIBILITY_MODULE, "crate::foo", "crate::foo::bar");

    resolver_set_crate_name(&resolver, "crate");

    // Test access from target module (should work)
    resolver_set_current_module(&resolver, "crate::foo");
    bool accessible = resolver_check_visibility(&resolver, sym);
    REQUIRE_MESSAGE(accessible, "Module-restricted symbol should be accessible from target module");

    // Test access from descendant of target module (should work)
    resolver_set_current_module(&resolver, "crate::foo::nested");
    accessible = resolver_check_visibility(&resolver, sym);
    REQUIRE_MESSAGE(accessible, "Module-restricted symbol should be accessible from descendant of target module");

    // Test access from outside target module (should fail)
    resolver_set_current_module(&resolver, "crate::bar");
    accessible = resolver_check_visibility(&resolver, sym);
    REQUIRE_MESSAGE(!accessible, "Module-restricted symbol should NOT be accessible outside target module");

    symbol_table_destroy(table);
    arena_destroy_contents(&arena);
}

TEST_CASE("resolver lookup reports visibility errors") {
    Arena arena;
    arena_init(&arena, 4096);

    SymbolTable* table = symbol_table_create();
    TypeContext* types = nullptr;
    Resolver resolver;
    resolver_init(&resolver, table, types, &arena);

    // Create a private function in "crate::foo"
    Symbol const* sym = create_test_symbol(table, "private_func", SYMBOL_FUNCTION,
                                           VISIBILITY_PRIVATE, nullptr, "crate::foo");
    (void)sym;

    resolver_set_crate_name(&resolver, "crate");

    // Try to access from same module (should succeed)
    resolver_set_current_module(&resolver, "crate::foo");
    ResolveResult result = resolver_resolve_function(&resolver, "private_func");
    REQUIRE_MESSAGE(result.success, "Should be able to access private function from same module");
    REQUIRE(result.error_code == RESOLVE_OK);

    // Try to access from different module (should fail with visibility error)
    resolver_set_current_module(&resolver, "crate::bar");
    result = resolver_resolve_function(&resolver, "private_func");
    REQUIRE_MESSAGE(!result.success, "Should NOT be able to access private function from different module");
    REQUIRE(result.error_code == RESOLVE_ERR_VISIBILITY);

    symbol_table_destroy(table);
    arena_destroy_contents(&arena);
}

TEST_CASE("visibility lookup works without module context") {
    Arena arena;
    arena_init(&arena, 4096);

    SymbolTable* table = symbol_table_create();
    TypeContext* types = nullptr;
    Resolver resolver;
    resolver_init(&resolver, table, types, &arena);

    // Create symbols without setting module context
    Symbol const* pub_sym =
        create_test_symbol(table, "pub_var", SYMBOL_VARIABLE, VISIBILITY_PUBLIC, nullptr, nullptr);
    Symbol const* priv_sym = create_test_symbol(table, "priv_var", SYMBOL_VARIABLE,
                                                VISIBILITY_PRIVATE, nullptr, nullptr);

    // Without module context, should allow public and private
    bool accessible = resolver_check_visibility(&resolver, pub_sym);
    REQUIRE_MESSAGE(accessible, "Public symbol should be accessible without module context");

    accessible = resolver_check_visibility(&resolver, priv_sym);
    REQUIRE_MESSAGE(accessible, "Private symbol should be accessible without module context");

    symbol_table_destroy(table);
    arena_destroy_contents(&arena);
}

TEST_CASE("nested module visibility follows ancestry") {
    Arena arena;
    arena_init(&arena, 4096);

    SymbolTable* table = symbol_table_create();
    TypeContext* types = nullptr;
    Resolver resolver;
    resolver_init(&resolver, table, types, &arena);

    // Create various symbols in nested modules
    Symbol const* sym1 = create_test_symbol(table, "func1", SYMBOL_FUNCTION, VISIBILITY_PUBLIC,
                                            nullptr, "crate::a::b::c");
    Symbol const* sym2 = create_test_symbol(table, "func2", SYMBOL_FUNCTION, VISIBILITY_SUPER,
                                            nullptr, "crate::a::b::c");
    Symbol const* sym3 = create_test_symbol(table, "func3", SYMBOL_FUNCTION, VISIBILITY_PRIVATE,
                                            nullptr, "crate::a::b::c");

    resolver_set_crate_name(&resolver, "crate");

    // Access from deeply nested module
    resolver_set_current_module(&resolver, "crate::a::b::c::d::e");

    bool accessible = resolver_check_visibility(&resolver, sym1);
    REQUIRE_MESSAGE(accessible, "Public should be accessible from child");

    accessible = resolver_check_visibility(&resolver, sym2);
    REQUIRE_MESSAGE(accessible, "Super should be accessible from descendant");

    accessible = resolver_check_visibility(&resolver, sym3);
    REQUIRE_MESSAGE(!accessible, "Private should NOT be accessible from child module");

    symbol_table_destroy(table);
    arena_destroy_contents(&arena);
}

} // namespace


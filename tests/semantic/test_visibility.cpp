/**
 * @file test_visibility.cpp
 * @brief Tests for visibility enforcement in semantic analysis
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 */

#include "vj/scope.hpp"
#include "vj/symbol_table.hpp"
#include "vj/resolver.hpp"
#include "vj/arena.hpp"
#include "vj/type.hpp"


#include <cstdio>
#include <cstring>
#include <cassert>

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

void test_public_visibility() {
    printf("Testing public visibility...\n");

    Arena arena;
    arena_init(&arena, 4096);
    printf("  Arena initialized\n");

    SymbolTable* table = symbol_table_create();
    printf("  Symbol table created\n");

    TypeContext* types = nullptr;
    Resolver resolver;
    resolver_init(&resolver, table, types, &arena);
    printf("  Resolver initialized\n");

    // Create a public symbol in module "crate::foo"
    Symbol const* sym = create_test_symbol(table, "pub_func", SYMBOL_FUNCTION, VISIBILITY_PUBLIC,
                                           nullptr, "crate::foo");
    printf("  Symbol created: %p\n", (void*)sym);

    // Test access from different module
    resolver_set_current_module(&resolver, "crate::bar");
    resolver_set_crate_name(&resolver, "crate");
    printf("  Resolver context set\n");

    bool const accessible = resolver_check_visibility(&resolver, sym);
    printf("  Visibility checked: %d\n", static_cast<int>(accessible));
    assert(accessible && "Public symbol should be accessible from anywhere");

    // Note: symbol_table_destroy() is not called because symbols live in
    // the SymbolTable which we're intentionally leaking for simplicity.
    // In production, the module_path strings would be arena-allocated.
    printf("  About to destroy arena\n");
    symbol_table_destroy(table);
    arena_destroy_contents(&arena);
    printf("✓ Public visibility works!\n");
}

void test_private_visibility() {
    printf("Testing private visibility...\n");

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
    assert(accessible && "Private symbol should be accessible from same module");

    // Test access from different module (should fail)
    resolver_set_current_module(&resolver, "crate::bar");

    accessible = resolver_check_visibility(&resolver, sym);
    assert(!accessible && "Private symbol should NOT be accessible from different module");

    symbol_table_destroy(table);
    arena_destroy_contents(&arena);
    printf("✓ Private visibility works!\n");
}

void test_crate_visibility() {
    printf("Testing pub(crate) visibility...\n");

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
    assert(accessible && "Crate-visible symbol should be accessible within same crate");

    // Test access from nested module in same crate (should work)
    resolver_set_current_module(&resolver, "crate::foo::nested");
    accessible = resolver_check_visibility(&resolver, sym);
    assert(accessible && "Crate-visible symbol should be accessible from nested modules in same crate");

    // Test access from different crate (should fail - but we simulate with different prefix)
    resolver_set_current_module(&resolver, "other_crate::module");
    accessible = resolver_check_visibility(&resolver, sym);
    assert(!accessible && "Crate-visible symbol should NOT be accessible from different crate");

    symbol_table_destroy(table);
    arena_destroy_contents(&arena);
    printf("✓ Crate visibility works!\n");
}

void test_super_visibility() {
    printf("Testing pub(super) visibility...\n");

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
    assert(accessible && "Super-visible symbol should be accessible from parent module");

    // Test access from sibling module (should work - same parent)
    resolver_set_current_module(&resolver, "crate::foo::baz");
    accessible = resolver_check_visibility(&resolver, sym);
    assert(accessible && "Super-visible symbol should be accessible from sibling module");

    // Test access from unrelated module (should fail)
    resolver_set_current_module(&resolver, "crate::other");
    accessible = resolver_check_visibility(&resolver, sym);
    assert(!accessible && "Super-visible symbol should NOT be accessible from unrelated module");

    symbol_table_destroy(table);
    arena_destroy_contents(&arena);
    printf("✓ Super visibility works!\n");
}

void test_module_path_visibility() {
    printf("Testing pub(in path) visibility...\n");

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
    assert(accessible && "Module-restricted symbol should be accessible from target module");

    // Test access from descendant of target module (should work)
    resolver_set_current_module(&resolver, "crate::foo::nested");
    accessible = resolver_check_visibility(&resolver, sym);
    assert(accessible && "Module-restricted symbol should be accessible from descendant of target module");

    // Test access from outside target module (should fail)
    resolver_set_current_module(&resolver, "crate::bar");
    accessible = resolver_check_visibility(&resolver, sym);
    assert(!accessible && "Module-restricted symbol should NOT be accessible outside target module");

    symbol_table_destroy(table);
    arena_destroy_contents(&arena);
    printf("✓ Module path visibility works!\n");
}

void test_visibility_in_resolver_lookup() {
    printf("Testing visibility enforcement in resolver lookups...\n");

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
    assert(result.success && "Should be able to access private function from same module");
    assert(result.error_code == RESOLVE_OK);

    // Try to access from different module (should fail with visibility error)
    resolver_set_current_module(&resolver, "crate::bar");
    result = resolver_resolve_function(&resolver, "private_func");
    assert(!result.success && "Should NOT be able to access private function from different module");
    assert(result.error_code == RESOLVE_ERR_VISIBILITY);

    symbol_table_destroy(table);
    arena_destroy_contents(&arena);
    printf("✓ Visibility enforcement in resolver lookups works!\n");
}

void test_no_module_context() {
    printf("Testing visibility without module context...\n");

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
    assert(accessible && "Public symbol should be accessible without module context");

    accessible = resolver_check_visibility(&resolver, priv_sym);
    assert(accessible && "Private symbol should be accessible without module context");

    symbol_table_destroy(table);
    arena_destroy_contents(&arena);
    printf("✓ No module context case works!\n");
}

void test_nested_module_access() {
    printf("Testing nested module access patterns...\n");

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
    assert(accessible && "Public should be accessible from child");

    accessible = resolver_check_visibility(&resolver, sym2);
    assert(accessible && "Super should be accessible from descendant");

    accessible = resolver_check_visibility(&resolver, sym3);
    assert(!accessible && "Private should NOT be accessible from child module");

    symbol_table_destroy(table);
    arena_destroy_contents(&arena);
    printf("✓ Nested module access works!\n");
}

} // namespace

int main(void) {
    printf("=== Visibility Enforcement Tests ===\n\n");
    printf("Starting tests...\n");
    fflush(stdout);

    test_public_visibility();
    test_private_visibility();
    test_crate_visibility();
    test_super_visibility();
    test_module_path_visibility();
    test_visibility_in_resolver_lookup();
    test_no_module_context();
    test_nested_module_access();

    printf("\n=== All visibility enforcement tests passed! ===\n");
    return 0;
}
#include "vj/ast.hpp"

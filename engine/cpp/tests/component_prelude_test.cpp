#include "support/require.hpp"
#include "vj/arena.hpp"
#include "vj/compiler_host_contract.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/scope.hpp"
#include "vj/symbol_table.hpp"
#include "vj/type.hpp"
#include "support/isolated_module_runner.hpp"

#include <cstdio>
#include <cstring>

// Exact historical spellings are negative test data, not replacement VJ APIs.
static constexpr const char* retired_functions[]{
    "flush", "clear", "readln", "clock", "type", "len", "push", "pop", "array", "str",
    "map_new", "map_set", "map_get", "map_has", "map_remove", "map_size", "map_keys",
    "map_values", "map_clear", "map_free", "set_new", "set_add", "set_has", "set_remove",
    "set_size", "set_values", "set_clear", "set_free", "vec_new", "vec_push", "vec_pop",
    "vec_get", "vec_set", "vec_size", "vec_remove", "vec_clear", "vec_contains",
    "vec_capacity", "vec_free",
};

static void product_prelude_declares_one_typed_core_capability() {
    auto* arena = arena_create(16 * 1024 * 1024);
    VJ_TEST_REQUIRE(arena);
    TypeContext types{};
    VJ_TEST_REQUIRE(type_context_init(&types, arena));
    auto* analyzer = semantic_analyzer_create(nullptr, &types, arena);
    VJ_TEST_REQUIRE(analyzer);
    VJ_TEST_REQUIRE(semantic_register_builtins(analyzer));

    unsigned functions = 0;
    scope_foreach(analyzer->symbol_table->global_scope, [](Symbol* symbol, void* opaque) {
        if (symbol->kind != SYMBOL_FUNCTION) return;
        // Compiler-private generic intrinsics are intentionally registered in
        // the analyzer but are not part of the public CorePrelude surface.
        if (symbol->flags & SYMBOL_FLAG_COMPILER_PRIVATE) return;
        ++*static_cast<unsigned*>(opaque);
        VJ_TEST_REQUIRE(symbol->flags & SYMBOL_FLAG_BUILTIN);
        const auto* contract = vj_compiler_host_contract(
            static_cast<VJCompilerHostIdentity>(symbol->compiler_host_identity));
        VJ_TEST_REQUIRE(contract && contract->module == vj_core_host_module);
        VJ_TEST_REQUIRE(contract->publication == VJCompilerHostPublication::CorePrelude);
        VJ_TEST_REQUIRE(std::strcmp(symbol->name, contract->name) == 0);
        VJ_TEST_REQUIRE(symbol->type && symbol->type->kind == TypeKind::TYPE_FUNCTION);
        VJ_TEST_REQUIRE(type_function_param_count(symbol->type) == contract->arity);
    }, &functions);
    VJ_TEST_REQUIRE(functions == 1);
    const auto* check = symbol_table_lookup(analyzer->symbol_table, "assert");
    VJ_TEST_REQUIRE(check && check->compiler_host_identity ==
        static_cast<unsigned>(VJCompilerHostIdentity::Assert));
    VJ_TEST_REQUIRE(type_function_param_count(check->type) == 2);
    VJ_TEST_REQUIRE(type_function_param(check->type, 0)->kind == TypeKind::TYPE_BOOL);
    VJ_TEST_REQUIRE(type_function_param(check->type, 1)->kind == TypeKind::TYPE_STRING);
    VJ_TEST_REQUIRE(type_function_return(check->type)->kind == TypeKind::TYPE_VOID);
    for (const auto* name : retired_functions) {
        if (symbol_table_lookup(analyzer->symbol_table, name))
            std::fprintf(stderr, "retired prelude function remains published: %s\n", name);
        VJ_TEST_REQUIRE(!symbol_table_lookup(analyzer->symbol_table, name));
    }
    unsigned compiler_private = 0;
    for (const auto& contract : vj_compiler_host_contracts()) {
        if (contract.publication != VJCompilerHostPublication::CompilerPrivate) continue;
        ++compiler_private;
        VJ_TEST_REQUIRE(!symbol_table_lookup(analyzer->symbol_table, contract.name));
    }
    VJ_TEST_REQUIRE(compiler_private == 4);
    const auto* task_close = symbol_table_lookup(analyzer->symbol_table, "_task_close");
    VJ_TEST_REQUIRE(task_close && (task_close->flags & SYMBOL_FLAG_COMPILER_PRIVATE));
    for (const auto* name : {"int", "float", "bool", "string", "void", "Bytes", "Map", "Set"})
        VJ_TEST_REQUIRE(symbol_table_lookup(analyzer->symbol_table, name));

    semantic_analyzer_destroy(analyzer);
    type_context_destroy(&types);
    arena_destroy(arena);
    std::puts("Product prelude: one typed core capability; 39 retired declarations absent");
}

int main(int argc, char** argv) {
    vj::test::IsolatedModuleRunner modules;
    const int configured = modules.configure(argc, argv, "component prelude");
    if (configured != 0) return configured;
    modules.run("product_prelude_declares_one_typed_core_capability",
        product_prelude_declares_one_typed_core_capability);
    return modules.finish();
}

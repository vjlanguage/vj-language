#pragma once

#include "vj/checked_source_owner.hpp"
#include "vj/semantic_body_store.hpp"
#include "vj/semantic_dependency_codec.hpp"
#include "vj/checked_body_image_codec.hpp"
#include "require.hpp"
#include <algorithm>
#include <filesystem>
#include <iostream>

inline void packed_dependency_wire_rejects_malformed_tables() {
    using namespace vj::semantic;
    struct Writer {
        body_image::detail::Writer wire;
        void u32(std::uint32_t value) { wire.field(value); }
        void string(const char* data, std::size_t size) { wire.field(std::string(data, size)); }
    };
    struct Reader {
        body_image::detail::Reader wire;
        bool ok = true;
        std::uint32_t u32() { std::uint32_t value{}; wire.field(value); ok = wire.good; return value; }
        std::string string() { std::string value; wire.field(value); ok = wire.good; return value; }
        bool count(std::uint32_t value) { return ok && value <= semantic_dependency_limit; }
    };
    const std::vector<SemanticModuleDependency> original{
        {"package/foreign.vj", std::string(64, 'a')},
        {"package/bridge.vj", std::string(64, 'b')}};
    Writer encoded;
    VJ_TEST_REQUIRE(write_semantic_dependencies(encoded, original) && encoded.wire.good);
    Reader reader{body_image::detail::Reader{encoded.wire.bytes}};
    std::size_t budget = original.size();
    std::vector<SemanticModuleDependency> restored;
    VJ_TEST_REQUIRE(read_semantic_dependencies(reader, restored, budget));
    VJ_TEST_REQUIRE(restored == original && budget == 0 && reader.wire.position == encoded.wire.bytes.size());
    // A second table cannot reset the package-wide row budget.
    Reader exhausted{body_image::detail::Reader{encoded.wire.bytes}};
    VJ_TEST_REQUIRE(!read_semantic_dependencies(exhausted, restored, budget));
    VJ_TEST_REQUIRE(restored == original && budget == 0);
    const auto reject_wire = [&](std::span<const std::uint8_t> bytes) {
        Reader input{body_image::detail::Reader{bytes}};
        auto retained = original;
        std::size_t remaining = 7;
        VJ_TEST_REQUIRE(!read_semantic_dependencies(input, retained, remaining));
        VJ_TEST_REQUIRE(retained == original && remaining == 7);
    };
    for (std::size_t size = 0; size < encoded.wire.bytes.size(); ++size)
        reject_wire(std::span(encoded.wire.bytes).first(size));
    const auto reject_rows = [&](std::vector<SemanticModuleDependency> rows) {
        Writer invalid;
        VJ_TEST_REQUIRE(!write_semantic_dependencies(invalid, rows) && invalid.wire.bytes.empty());
        // Bypass row validation only to construct invalid input for the decoder.
        invalid.u32(static_cast<std::uint32_t>(rows.size()));
        for (const auto& row : rows) {
            invalid.string(row.module.data(), row.module.size());
            invalid.string(row.generation.data(), row.generation.size());
        }
        reject_wire(invalid.wire.bytes);
    };
    for (const auto& row : std::vector<SemanticModuleDependency>{
            {"", std::string(64, 'a')}, {std::string("bad\0path", 8), std::string(64, 'a')},
            {"package/item.vj", std::string(63, 'a')}, {"package/item.vj", std::string(65, 'a')},
            {"package/item.vj", std::string(64, 'g')}, {"package/item.vj", std::string(64, 'A')}})
        reject_rows({row});
    reject_rows({original[0], original[0]});
    Writer oversized; oversized.u32(static_cast<std::uint32_t>(semantic_dependency_limit + 1));
    reject_wire(oversized.wire.bytes);
    Writer empty;
    VJ_TEST_REQUIRE(write_semantic_dependencies(empty, {}));
    Reader empty_reader{body_image::detail::Reader{empty.wire.bytes}};
    VJ_TEST_REQUIRE(read_semantic_dependencies(empty_reader, restored, budget));
    VJ_TEST_REQUIRE(restored.empty() && budget == 0);
    std::cout << "packed dependency wire: round trip, truncation, malformed rows, duplicates and shared budget passed\n";
}

inline void packed_dependencies_retain_nominal_only_owners() {
    using vj::semantic::SemanticBodyBindings;
    using vj::semantic::SemanticBodyStore;
    std::string error;
    auto compiler = vj::semantic::CheckedSourceOwner::check(
        "func leaf() -> int { return 7; } func main() -> int { return leaf(); }",
        std::filesystem::absolute("tests/packedDependencyOwner.vj").string(), error);
    VJ_TEST_REQUIRE(compiler);
    auto* analyzer = const_cast<SemanticAnalyzer*>(compiler->graph().nodes()[0].analyzer);
    auto* leaf = symbol_table_lookup(analyzer->symbol_table, "leaf");
    VJ_TEST_REQUIRE(leaf);
    VJModuleCache cache{};
    cache.modules = hashtable_create(8);
    VJ_TEST_REQUIRE(cache.modules);
    VJModuleLoader loader{};
    loader.cache = &cache;
    const std::string provider_generation(64, 'b'), foreign_generation(64, 'a');
    auto bindings = std::make_shared<SemanticBodyBindings>();
    bindings->module_paths.emplace("package/foreign.vj", "/checked/foreign.vj");
    bindings->module_paths.emplace("relocated/foreign.vj", "/checked/foreign.vj");
    bindings->module_paths.emplace("package/provider.vj", "/checked/provider.vj");
    SemanticBodyStore provider_store, foreign_store;
    provider_store.bindings = bindings;
    foreign_store.bindings = bindings;
    ASTDecl nominal{};
    nominal.type = ASTDeclType::DECL_STRUCT;
    nominal.location.offset = 7;
    nominal.as.struct_decl.name = "Remote";
    nominal.as.struct_decl.name_length = 6;
    ASTDecl* declarations[]{&nominal};
    ASTProgram provider_program{}, foreign_program{};
    foreign_program.declarations = declarations;
    foreign_program.decl_count = 1;
    VJModule provider{}, foreign{};
    for (auto* module : {&provider, &foreign}) {
        module->status = MODULE_STATUS_LOADED;
        module->semantic_interface_only = true;
        module->semantic_pack_owner_path = "/checked/aggregate.vjp";
        module->semantic_pack_ownership = VJSemanticPackOwnership::INSTALLED_AGGREGATE;
        module->semantic_symbol_table = analyzer->symbol_table;
    }
    provider.resolved_path = "/checked/provider.vj";
    provider.checked_context_identity = provider_generation.c_str();
    provider.checked_body_store = &provider_store;
    provider.ast = &provider_program;
    foreign.resolved_path = "/checked/foreign.vj";
    foreign.checked_context_identity = foreign_generation.c_str();
    foreign.checked_body_store = &foreign_store;
    foreign.ast = &foreign_program;
    hashtable_set(cache.modules, provider.resolved_path, &provider);
    hashtable_set(cache.modules, foreign.resolved_path, &foreign);
    struct Restore final {
        SemanticAnalyzer* analyzer;
        VJModuleLoader* loader;
        Symbol* leaf;
        VJModule* owner;
        HashTable* cache;
        ~Restore() {
            analyzer->module_loader = loader;
            leaf->definition_owner = owner;
            hashtable_destroy(cache);
        }
    } restore{analyzer, analyzer->module_loader, leaf, leaf->definition_owner, cache.modules};
    analyzer->module_loader = &loader;
    leaf->definition_owner = &provider;
    const auto admit = [&] { return vj::semantic::CheckedCompilationGraph::admit(*analyzer, error); };
    auto absent = admit();
    VJ_TEST_REQUIRE(absent && !absent->has_external_nominal_declaration(foreign.resolved_path, "Remote", 7));
    provider_store.dependencies.push_back({"package/foreign.vj", foreign_generation});
    auto admitted = admit();
    VJ_TEST_REQUIRE(admitted && admitted->has_external_nominal_declaration(foreign.resolved_path, "Remote", 7));
    VJ_TEST_REQUIRE(std::count_if(admitted->nodes().begin(), admitted->nodes().end(),
        [&](const auto& node) { return node.definition_owner == &foreign; }) == 1);
    provider_store.dependencies[0].generation = provider_generation;
    VJ_TEST_REQUIRE(!admit());
    provider_store.dependencies[0].generation = foreign_generation;
    provider_store.dependencies.push_back({"relocated/foreign.vj", foreign_generation});
    VJ_TEST_REQUIRE(!admit());
    provider_store.dependencies.pop_back();
    bindings->module_paths.erase("package/foreign.vj");
    VJ_TEST_REQUIRE(!admit());
    bindings->module_paths.emplace("package/foreign.vj", foreign.resolved_path);
    foreign.semantic_pack_ownership = VJSemanticPackOwnership::NONE;
    VJ_TEST_REQUIRE(!admit());
    foreign.semantic_pack_ownership = VJSemanticPackOwnership::INSTALLED_AGGREGATE;
    foreign.checked_body_store = nullptr;
    VJ_TEST_REQUIRE(!admit());
    foreign.checked_body_store = &foreign_store;
    foreign_store.dependencies.push_back({"package/provider.vj", provider_generation});
    auto cycle = admit();
    VJ_TEST_REQUIRE(cycle && std::count_if(cycle->nodes().begin(), cycle->nodes().end(),
        [&](const auto& node) { return node.definition_owner == &foreign; }) == 1);
    foreign_store.dependencies.clear();

    SemanticBodyStore equivalent;
    equivalent.bindings = bindings;
    equivalent.dependencies.push_back({"relocated/foreign.vj", foreign_generation});
    VJ_TEST_REQUIRE(vj::semantic::semantic_dependency_tables_equal(provider_store, equivalent));
    equivalent.dependencies[0].generation = provider_generation;
    VJ_TEST_REQUIRE(!vj::semantic::semantic_dependency_tables_equal(provider_store, equivalent));
    equivalent.dependencies[0] = {"package/provider.vj", foreign_generation};
    VJ_TEST_REQUIRE(!vj::semantic::semantic_dependency_tables_equal(provider_store, equivalent));
    equivalent.dependencies[0] = {"relocated/foreign.vj", foreign_generation};
    provider_store.dependencies.push_back({"package/provider.vj", provider_generation});
    equivalent.dependencies.push_back({"package/provider.vj", provider_generation});
    VJ_TEST_REQUIRE(vj::semantic::semantic_dependency_tables_equal(provider_store, equivalent));
    std::reverse(equivalent.dependencies.begin(), equivalent.dependencies.end());
    VJ_TEST_REQUIRE(!vj::semantic::semantic_dependency_tables_equal(provider_store, equivalent));
    std::cout << "packed dependency owners: nominal-only closure, generation/alias/missing-owner rejection, bounded cycle and canonical collision witnesses passed\n";
}

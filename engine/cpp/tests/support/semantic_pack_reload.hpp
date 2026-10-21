#pragma once

#include "vj/checked_source_owner.hpp"
#include "vj/checked_source_program.hpp"
#include "vj/checked_program_artifact.hpp"
#include "vj/checked_program_artifact_file.hpp"
#include "vj/checked_callable_declaration.hpp"
#include "require.hpp"
#include "../../../../src/module/semantic_pack_owner.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <tuple>
#include <unistd.h>

inline void full_semantic_pack_reloads_preserve_canonical_generations() {
    using namespace vj::engine::cpp;
    std::string pattern = (std::filesystem::temp_directory_path() / "vjPackReloadXXXXXX").string();
    std::vector<char> writable(pattern.begin(), pattern.end()); writable.push_back('\0');
    const char* created = mkdtemp(writable.data()); VJ_TEST_REQUIRE(created);
    const std::filesystem::path root = std::filesystem::canonical(created);
    const auto project = root.string();
    std::cerr << "full semantic pack reload fixture: " << project << '\n';
    struct Cleanup final {
        std::filesystem::path root;
        ~Cleanup() { std::error_code ignored; std::filesystem::remove_all(root, ignored); }
    } cleanup{root};
    const auto write = [&](const char* name, const std::string& bytes) {
        std::ofstream stream(root / name, std::ios::binary); stream.write(bytes.data(), bytes.size());
        VJ_TEST_REQUIRE(stream.good());
    };
    write("aFirst.vj", "export func first() -> int { return 3; }\n");
    write("zLast.vj", "import a from \"./aFirst.vj\"; export { first as shared } from \"./aFirst.vj\"; "
                      "export func last() -> int { return a.first() + 1; }\n");
    const std::string text = "import a from \"./aFirst.vj\"; import z from \"./zLast.vj\"; "
                             "func main() -> int { return a.first() + z.last(); }\n";
    write("entry.vj", text);
    std::string error;
    auto checked = vj::semantic::CheckedSourceOwner::check(text, (root / "entry.vj").string(), error);
    if (!checked) std::cerr << error << '\n'; VJ_TEST_REQUIRE(checked);
    auto* producer = static_cast<VJModuleLoader*>(checked->graph().nodes()[0].analyzer->module_loader);
    VJ_TEST_REQUIRE(producer); producer->config.project_root = project.c_str();
    const auto* entry = symbol_table_lookup(checked->graph().nodes()[0].analyzer->symbol_table, "main");
    VJ_TEST_REQUIRE(entry);
    auto lowered = CheckedSourceProgram::lower_admitted_graph(checked->graph(), *entry, error);
    VJ_TEST_REQUIRE(lowered); lowered->attach_source_generation(checked);
    auto source = std::move(*lowered).publish(error);
    auto component = CheckedComponentProgram::freeze(source, 4096, error); VJ_TEST_REQUIRE(component);
    CheckedProgramArtifact::Digest producer_id{};
    const auto program_bytes = CheckedProgramArtifact::encode(*component, "entry.vj", producer_id, {}, error);
    VJ_TEST_REQUIRE(program_bytes);
    const auto program = (root / "provider.vjp").string();
    VJ_TEST_REQUIRE(write_checked_artifact_file(program.c_str(), *program_bytes, error));
    const char* old = std::getenv("VJ_BYTECODE_AGGREGATE_OUTPUT");
    const std::optional<std::string> previous = old ? std::optional<std::string>(old) : std::nullopt;
    struct RestoreEnvironment final {
        std::optional<std::string> previous;
        ~RestoreEnvironment() {
            if (previous) ::setenv("VJ_BYTECODE_AGGREGATE_OUTPUT", previous->c_str(), 1);
            else ::unsetenv("VJ_BYTECODE_AGGREGATE_OUTPUT");
        }
    } restore_environment{previous};
    VJ_TEST_REQUIRE(::setenv("VJ_BYTECODE_AGGREGATE_OUTPUT", program.c_str(), 1) == 0);
    const auto full_pack = (root / "all.vjsi").string();
    VJ_TEST_REQUIRE(module_semantic_pack_write(producer, full_pack.c_str(), "reload-producer", "reload-input", VJSemanticPackKind::APPLICATION));
    auto* first_source = module_cache_get(producer->cache, (root / "aFirst.vj").c_str());
    auto* last_source = module_cache_get(producer->cache, (root / "zLast.vj").c_str());
    VJ_TEST_REQUIRE(first_source && last_source);
    VJModule* first_modules[]{first_source};
    VJModuleCache first_cache{}; first_cache.arena = producer->arena;
    first_cache.modules = hashtable_create(1); VJ_TEST_REQUIRE(first_cache.modules);
    struct ReleaseTable final { HashTable* table; ~ReleaseTable() { hashtable_destroy(table); } } release_table{first_cache.modules};
    VJ_TEST_REQUIRE(hashtable_set(first_cache.modules, first_source->resolved_path, first_source));
    first_cache.module_list = first_modules; first_cache.module_count = first_cache.module_capacity = 1;
    VJModuleLoader first_view = *producer; first_view.cache = &first_cache;
    const auto first_pack = (root / "first.vjsi").string();
    VJ_TEST_REQUIRE(module_semantic_pack_write(&first_view, first_pack.c_str(), "reload-producer", "reload-input", VJSemanticPackKind::APPLICATION));
    Arena* arena = arena_create(4096); VJ_TEST_REQUIRE(arena);
    TypeContext types{}; VJ_TEST_REQUIRE(type_context_init(&types, arena));
    VJModuleResolverConfig config{}; config.project_root = project.c_str(); config.allow_relative = config.allow_absolute = true;
    auto* loader = module_loader_create(arena, &config); VJ_TEST_REQUIRE(loader);
    struct Release final {
        VJModuleLoader* loader; TypeContext* types; Arena* arena;
        ~Release() { module_loader_free(loader); type_context_destroy(types); arena_destroy(arena); }
    } release{loader, &types, arena};
    const auto admit = [&](const std::string& pack) { return module_semantic_pack_load(loader, &types, pack.c_str(), "reload-input"); };
    {
        std::ofstream original_file(root / "providerOriginal.vjp", std::ios::binary);
        original_file.write(reinterpret_cast<const char*>(program_bytes->data()), program_bytes->size());
        original_file.close(); VJ_TEST_REQUIRE(original_file.good());
        std::ofstream corrupt(program, std::ios::binary | std::ios::app);
        corrupt.put('x'); corrupt.close(); VJ_TEST_REQUIRE(corrupt.good());
        VJ_TEST_REQUIRE(!module_semantic_pack_validate_artifacts(first_pack.c_str(), "reload-input"));
        const bool accepted = admit(first_pack);
        std::cerr << "full semantic pack claimed aggregate: validator=0 admitted=" << accepted
                  << " cache=" << loader->cache->module_count << '\n';
        VJ_TEST_REQUIRE(!accepted && loader->cache->module_count == 0 && !loader->semantic_pack_owners);
        VJ_TEST_REQUIRE(write_checked_artifact_file(program.c_str(), *program_bytes, error));
    }
    VJ_TEST_REQUIRE(admit(first_pack));
    auto* first = module_cache_get(loader->cache, first_source->resolved_path);
    VJ_TEST_REQUIRE(first && module_is_authenticated_executable_owner(first));
    auto* binding = symbol_table_lookup(static_cast<SymbolTable*>(first->semantic_symbol_table), "first");
    VJ_TEST_REQUIRE(binding && binding->type && binding->declaration);
    const auto* signature = binding->type;
    const auto* body_store = first->checked_body_store;
    std::ifstream input(full_pack, std::ios::binary);
    const std::vector<unsigned char> original{std::istreambuf_iterator<char>(input), {}};
    VJ_TEST_REQUIRE(!input.bad() && original.size() > 28);
    const auto occurrences = [&](const std::string& text) {
        std::vector<std::size_t> offsets;
        auto start = original.begin();
        while (start != original.end()) {
            const auto found = std::search(start, original.end(), text.begin(), text.end());
            if (found == original.end()) break;
            offsets.push_back(static_cast<std::size_t>(found - original.begin()));
            start = found + 1;
        }
        return offsets;
    };
    unsigned char digest[crypto_hash_sha256_BYTES];
    VJ_TEST_REQUIRE(last_source->source);
    crypto_hash_sha256(digest, reinterpret_cast<const unsigned char*>(last_source->source), last_source->source_length);
    constexpr char digits[] = "0123456789abcdef";
    std::string last_digest;
    for (const auto byte : digest) { last_digest += digits[byte >> 4]; last_digest += digits[byte & 15]; }
    std::string first_context;
    VJ_TEST_REQUIRE(module_loader_checked_context_identity(producer, first_source, first_context, error));
    const auto source_offsets = occurrences(last_digest), dependency_offsets = occurrences(first_context);
    VJ_TEST_REQUIRE(source_offsets.size() == 1 && dependency_offsets.size() == 2);
    const auto* initial_map = loader->cache->modules;
    const auto* initial_list = loader->cache->module_list;
    const auto* initial_owners = loader->semantic_pack_owners;
    auto* initial_head = arena->current; const auto initial_used = initial_head->used;
    for (unsigned mutation = 0; mutation < 2; ++mutation) {
        auto bytes = original;
        const auto position = mutation == 0 ? source_offsets.front() : dependency_offsets.back();
        bytes[position] = bytes[position] == 'a' ? 'b' : 'a';
        std::uint64_t hash = 1469598103934665603ULL;
        for (std::size_t i = 28; i < bytes.size(); ++i) { hash ^= bytes[i]; hash *= 1099511628211ULL; }
        for (unsigned i = 0; i < 8; ++i) bytes[12 + i] = static_cast<unsigned char>(hash >> (8 * i));
        const auto bad = (root / (mutation == 0 ? "lateSource.vjsi" : "lateDependency.vjsi")).string();
        std::ofstream output(bad, std::ios::binary);
        output.write(reinterpret_cast<const char*>(bytes.data()), bytes.size()); output.close();
        VJ_TEST_REQUIRE(output.good());
        VJ_TEST_REQUIRE(module_semantic_pack_validate_artifacts(bad.c_str(), "reload-input"));
        VJ_TEST_REQUIRE(!admit(bad));
        VJ_TEST_REQUIRE(loader->cache->modules == initial_map && loader->cache->module_list == initial_list &&
                        loader->cache->module_count == 1 && loader->semantic_pack_owners == initial_owners &&
                        arena->current == initial_head && initial_head->used == initial_used &&
                        module_cache_get(loader->cache, first->resolved_path) == first &&
                        !module_cache_get(loader->cache, last_source->resolved_path) && binding->type == signature);
    }
    VJ_TEST_REQUIRE(admit(full_pack));
    auto* last = module_cache_get(loader->cache, last_source->resolved_path);
    VJ_TEST_REQUIRE(last && last != first && loader->cache->module_count == 2 &&
                    module_cache_get(loader->cache, first->resolved_path) == first && first->checked_body_store == body_store);
    const auto* forwarded = module_get_symbol(last, "shared", 6);
    VJ_TEST_REQUIRE(forwarded && forwarded->checked_binding == binding && forwarded->declaration == binding->declaration);
    const auto* map = loader->cache->modules;
    const auto* list = loader->cache->module_list;
    const auto* owners = loader->semantic_pack_owners;
    const auto* registry = static_cast<const vj::semantic::SemanticPackOwners*>(owners);
    VJ_TEST_REQUIRE(registry && registry->packs.size() == 2);
    const auto registry_capacity = registry->packs.capacity();
    const auto owned_storage = [&] {
        std::vector<std::tuple<const ArenaBlock*, const void*, std::size_t, std::size_t>> result;
        for (const auto& pack : registry->packs)
            for (auto* block = pack->arena->current; block; block = block->next)
                result.emplace_back(block, block->memory, block->size, block->used);
        return result;
    };
    const auto retained_storage = owned_storage();
    const std::weak_ptr<const vj::semantic::SemanticBodyBindings> first_lifetime = body_store->bindings;
    const std::weak_ptr<const vj::semantic::SemanticBodyBindings> last_lifetime = last->checked_body_store->bindings;
    auto* head = arena->current; const auto used = head->used;
    for (unsigned iteration = 0; iteration < 8; ++iteration) {
        VJ_TEST_REQUIRE(admit(full_pack));
        VJ_TEST_REQUIRE(loader->cache->modules == map && loader->cache->module_list == list &&
                        loader->cache->module_count == 2 && loader->semantic_pack_owners == owners &&
                        arena->current == head && head->used == used &&
                        module_cache_get(loader->cache, first->resolved_path) == first &&
                        binding->type == signature && first->checked_body_store == body_store &&
                        module_get_symbol(last, "shared", 6)->checked_binding == binding &&
                        registry->packs.size() == 2 && registry->packs.capacity() == registry_capacity &&
                        owned_storage() == retained_storage);
        const auto callable = vj::engine::cpp::CheckedCallableDeclaration::admit(*binding, nullptr, error);
        VJ_TEST_REQUIRE(callable && callable->signature() == signature);
    }
    VJ_TEST_REQUIRE(!first_lifetime.expired() && !last_lifetime.expired());
    module_loader_free(loader); release.loader = nullptr;
    VJ_TEST_REQUIRE(first_lifetime.expired() && last_lifetime.expired());
    std::cout << "full semantic pack reload: two late failures, recovery, mixed generations, canonical re-export and eight duplicate admissions preserve owners passed\n";
}

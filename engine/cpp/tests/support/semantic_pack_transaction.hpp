#pragma once

#include "vj/checked_source_owner.hpp"
#include "vj/module.hpp"
#include "require.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <unistd.h>
#include <tuple>
#include <array>

inline std::size_t semantic_pack_arena_bytes(const Arena* arena) {
    std::size_t bytes = 0;
    for (auto* block = arena->current; block; block = block->next) bytes += block->used;
    return bytes;
}

inline void full_semantic_pack_rejection_preserves_loader_storage() {
    // Complete production serialization/hydration, not only the dependency-row codec.
    // Fixtures own at most 1 MiB, and remain discoverable after an abort for evidence.
    std::string pattern = (std::filesystem::temp_directory_path() / "vjPackTransactionXXXXXX").string();
    std::vector<char> writable(pattern.begin(), pattern.end());
    writable.push_back('\0');
    const char* created = mkdtemp(writable.data());
    VJ_TEST_REQUIRE(created);
    const std::filesystem::path root(created);
    const auto project = root.string();
    std::cerr << "full semantic pack fixture: " << root.string() << '\n';
    struct RemoveFixture final {
        std::filesystem::path root;
        ~RemoveFixture() { std::error_code ignored; std::filesystem::remove_all(root, ignored); }
    } cleanup{root};
    const auto write = [&](const char* name, const std::string& bytes) {
        std::ofstream stream(root / name, std::ios::binary);
        stream.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        VJ_TEST_REQUIRE(stream.good());
    };
    write("aFirst.vj", "export func first() -> int { return 3; }\n");
    write("zLast.vj", "export func last() -> int { return 4; }\n");
    const std::string source = "import a from \"./aFirst.vj\"; import z from \"./zLast.vj\"; "
                               "func main() -> int { return a.first() + z.last(); }\n";
    write("entry.vj", source);
    std::string error;
    auto checked = vj::semantic::CheckedSourceOwner::check(source, (root / "entry.vj").string(), error);
    if (!checked) std::cerr << error << '\n';
    VJ_TEST_REQUIRE(checked);
    auto* producer = static_cast<VJModuleLoader*>(checked->graph().nodes()[0].analyzer->module_loader);
    VJ_TEST_REQUIRE(producer);
    producer->config.project_root = project.c_str();
    const auto pack = (root / "provider.vjsi").string();
    VJ_TEST_REQUIRE(module_semantic_pack_write(producer, pack.c_str(), "transaction-test-producer",
                                             "transaction-test-input", VJSemanticPackKind::APPLICATION));
    VJ_TEST_REQUIRE(std::filesystem::file_size(pack) < 1024 * 1024);
    const auto probe = [&](bool conflict) {
    Arena* arena = arena_create(4096);
    VJ_TEST_REQUIRE(arena);
    TypeContext types{};
    VJ_TEST_REQUIRE(type_context_init(&types, arena));
    VJModuleResolverConfig config{};
    config.project_root = project.c_str();
    config.allow_relative = true;
    config.allow_absolute = true;
    auto* loader = module_loader_create(arena, &config);
    VJ_TEST_REQUIRE(loader);
    struct ReleaseLoader final {
        VJModuleLoader* loader;
        TypeContext* types;
        Arena* arena;
        ~ReleaseLoader() { module_loader_free(loader); type_context_destroy(types); arena_destroy(arena); }
    } release{loader, &types, arena};
    const auto last = (root / "zLast.vj").string();
    auto* sentinel = module_create(arena, "sentinel", 8, last.c_str(), last.size());
    VJ_TEST_REQUIRE(sentinel);
    sentinel->resolved_path = sentinel->path;
    sentinel->resolved_path_length = sentinel->path_length;
    if (conflict) {
        module_cache_add(loader->cache, sentinel);
        VJ_TEST_REQUIRE(loader->cache->module_count == 1 && module_cache_get(loader->cache, last.c_str()) == sentinel);
    }
    const auto count = loader->cache->module_count;
    const auto used = semantic_pack_arena_bytes(arena);
    const auto* owners = loader->semantic_pack_owners;
    const auto* cached_map = loader->cache->modules;
    const auto* cached_list = loader->cache->module_list;
    const auto capacity = loader->cache->module_capacity;
    const auto map_count = hashtable_size(cached_map);
    using Block = std::tuple<const ArenaBlock*, const void*, std::size_t, std::size_t, const ArenaBlock*>;
    const auto blocks = [&] {
        std::vector<Block> result;
        for (auto* block = arena->current; block; block = block->next)
            result.emplace_back(block, block->memory, block->size, block->used, block->next);
        return result;
    };
    const auto previous_blocks = blocks();
    const auto type_count = types.type_count, type_capacity = types.type_capacity;
    const auto next_type = types.next_type_id, next_variable = types.next_var_id;
    const auto* registry = types.types;
    const auto* instantiations = types.instantiation_cache;
    const std::vector<Type*> registered(types.types, types.types + types.type_count);
    const auto primitive_pointers = [&] {
        return std::array{types.type_void, types.type_null, types.type_bool, types.type_int,
            types.type_float, types.type_string, types.type_bytes, types.type_any,
            types.type_object, types.type_never, types.type_unknown, types.type_error};
    };
    const auto primitives = primitive_pointers();
    std::vector<std::tuple<TypeKind, std::uint32_t, std::uint32_t>> primitive_shapes;
    for (const auto* type : primitives) primitive_shapes.emplace_back(type->kind, type->flags, type->id);

    const bool admitted = module_semantic_pack_load(loader, &types, pack.c_str(), "transaction-test-input");
    const auto after = semantic_pack_arena_bytes(arena);
    if (!conflict) {
        VJ_TEST_REQUIRE(admitted && module_cache_get(loader->cache, (root / "aFirst.vj").c_str()) &&
                        module_cache_get(loader->cache, last.c_str()) && loader->semantic_pack_owners);
        module_free(sentinel);
        std::cerr << "full semantic pack positive admission passed\n";
        return;
    }
    std::cerr << "full semantic pack collision: admitted=" << admitted << " cache=" << count << "->"
              << loader->cache->module_count << " arena=" << used << "->" << after << '\n';
    VJ_TEST_REQUIRE(!admitted);
    VJ_TEST_REQUIRE(loader->cache->module_count == count &&
                    module_cache_get(loader->cache, last.c_str()) == sentinel &&
                    !module_cache_get(loader->cache, (root / "aFirst.vj").c_str()));
    VJ_TEST_REQUIRE(loader->semantic_pack_owners == owners);
    VJ_TEST_REQUIRE(after == used && blocks() == previous_blocks);
    VJ_TEST_REQUIRE(loader->cache->modules == cached_map && loader->cache->module_list == cached_list &&
                    loader->cache->module_capacity == capacity && hashtable_size(cached_map) == map_count);
    VJ_TEST_REQUIRE(types.types == registry && types.type_count == type_count &&
                    types.type_capacity == type_capacity && types.next_type_id == next_type &&
                    types.next_var_id == next_variable && types.instantiation_cache == instantiations &&
                    primitive_pointers() == primitives &&
                    std::equal(registered.begin(), registered.end(), types.types));
    for (std::size_t i = 0; i < primitives.size(); ++i)
        VJ_TEST_REQUIRE(primitive_shapes[i] == std::make_tuple(primitives[i]->kind, primitives[i]->flags, primitives[i]->id));
    for (unsigned attempt = 0; attempt < 7; ++attempt) {
        VJ_TEST_REQUIRE(!module_semantic_pack_load(loader, &types, pack.c_str(), "transaction-test-input"));
        VJ_TEST_REQUIRE(blocks() == previous_blocks && loader->semantic_pack_owners == owners &&
                        loader->cache->modules == cached_map && loader->cache->module_list == cached_list &&
                        loader->cache->module_count == count && module_cache_get(loader->cache, last.c_str()) == sentinel);
    }
    module_free(sentinel);
    };
    probe(false);
    probe(true);
    std::cout << "full semantic pack transaction: late collision preserves cache and loader storage passed\n";
}

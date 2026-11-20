#include "support/isolated_module_runner.hpp"
#include "support/require.hpp"
#include "vj/arena.hpp"
#include "vj/module.hpp"

#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

namespace {

struct ModuleFixture {
    std::filesystem::path root = vj::test::module_temp_root() / "canonical-cache-identity";
    std::string project_root = root.string();
    Arena* arena = nullptr;
    VJModuleLoader* loader = nullptr;

    ModuleFixture() {
        std::filesystem::create_directories(root / "sub");
        std::ofstream entry_file(root / "entry.vj");
        std::ofstream other_file(root / "other.vj");
        VJ_TEST_REQUIRE(entry_file.good() && other_file.good());
        entry_file << "export func value() -> int { return 1; }\n";
        other_file << "export func value() -> int { return 2; }\n";
        entry_file.close();
        other_file.close();
        std::filesystem::create_symlink("entry.vj", root / "alias.vj");

        VJModuleResolverConfig config = {
            .search_paths = nullptr,
            .search_path_count = 0,
            .std_lib_path = nullptr,
            .project_root = project_root.c_str(),
            .allow_relative = true,
            .allow_absolute = true,
        };
        arena = arena_create(16384);
        VJ_TEST_REQUIRE(arena != nullptr);
        loader = module_loader_create(arena, &config);
        VJ_TEST_REQUIRE(loader != nullptr);
    }

    ~ModuleFixture() { arena_destroy(arena); }
};

void canonical_paths_share_identity() {
    ModuleFixture fixture;
    const auto entry = (fixture.root / "entry.vj").string();
    const auto alias = (fixture.root / "alias.vj").string();
    const auto variant = (fixture.root / "sub/../entry.vj").string();
    VJ_TEST_REQUIRE(module_loader_paths_share_cache_key(
        fixture.loader, alias.c_str(), entry.c_str()));
    VJ_TEST_REQUIRE(module_loader_paths_share_cache_key(
        fixture.loader, variant.c_str(), entry.c_str()));
}

void distinct_modules_keep_distinct_identity() {
    ModuleFixture fixture;
    const auto entry = (fixture.root / "entry.vj").string();
    const auto other = (fixture.root / "other.vj").string();
    VJ_TEST_REQUIRE(!module_loader_paths_share_cache_key(
        fixture.loader, entry.c_str(), other.c_str()));
}

void self_import_is_rejected_with_stable_diagnostic() {
    ModuleFixture fixture;
    const auto entry = (fixture.root / "entry.vj").string();
    const auto variant = (fixture.root / "sub/../entry.vj").string();
    VJ_TEST_REQUIRE(module_loader_load(fixture.loader, "./entry.vj", variant.c_str()) == nullptr);
    VJ_TEST_REQUIRE(std::strcmp(module_loader_get_error(fixture.loader),
        "Module cannot import itself") == 0);
}

constexpr vj::test::IsolatedModule modules[]{
    {"canonical_paths_share_identity", canonical_paths_share_identity},
    {"distinct_modules_keep_distinct_identity", distinct_modules_keep_distinct_identity},
    {"self_import_is_rejected_with_stable_diagnostic", self_import_is_rejected_with_stable_diagnostic},
};

} // namespace

int main(int argc, char** argv) {
    return vj::test::run_isolated_modules(argc, argv, modules);
}

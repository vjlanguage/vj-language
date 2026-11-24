#include "isolated_doctest.hpp"
#include "support/isolated_module_runner.hpp"
#include "doctest/doctest.h"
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
        REQUIRE_UNARY(entry_file.good() && other_file.good());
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
        REQUIRE_UNARY(arena != nullptr);
        loader = module_loader_create(arena, &config);
        REQUIRE_UNARY(loader != nullptr);
    }

    ~ModuleFixture() { arena_destroy(arena); }
};

TEST_CASE("canonical_paths_share_identity") {
    ModuleFixture fixture;
    const auto entry = (fixture.root / "entry.vj").string();
    const auto alias = (fixture.root / "alias.vj").string();
    const auto variant = (fixture.root / "sub/../entry.vj").string();
    REQUIRE_UNARY(module_loader_paths_share_cache_key(
        fixture.loader, alias.c_str(), entry.c_str()));
    REQUIRE_UNARY(module_loader_paths_share_cache_key(
        fixture.loader, variant.c_str(), entry.c_str()));
}

TEST_CASE("distinct_modules_keep_distinct_identity") {
    ModuleFixture fixture;
    const auto entry = (fixture.root / "entry.vj").string();
    const auto other = (fixture.root / "other.vj").string();
    REQUIRE_UNARY(!module_loader_paths_share_cache_key(
        fixture.loader, entry.c_str(), other.c_str()));
}

TEST_CASE("self_import_is_rejected_with_stable_diagnostic") {
    ModuleFixture fixture;
    const auto entry = (fixture.root / "entry.vj").string();
    const auto variant = (fixture.root / "sub/../entry.vj").string();
    REQUIRE_UNARY(module_loader_load(fixture.loader, "./entry.vj", variant.c_str()) == nullptr);
    REQUIRE_UNARY(std::strcmp(module_loader_get_error(fixture.loader),
        "Module cannot import itself") == 0);
}


} // namespace

int main(int argc, char** argv) {
    return vj::test::run_doctest_modules(argc, argv, "GA");
}

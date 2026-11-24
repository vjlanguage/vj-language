#include "doctest/doctest.h"

#include "../../../src/module/semantic_pack_entry_import_index.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace {
struct ModulePath {
    std::string path;
    std::string identity;
};

struct CountingModules {
    const std::vector<ModulePath>& values;
    mutable std::size_t begin_calls = 0;

    auto begin() const {
        ++begin_calls;
        return values.begin();
    }
    auto end() const { return values.end(); }
    std::size_t size() const { return values.size(); }
};


auto add_identity_aliases = [](const ModulePath& module,
                               std::string_view project_namespace,
                               auto&& add_direct_path) {
    semantic_pack_add_identity_import_aliases(
        module.identity, module.path, project_namespace, add_direct_path);
};

TEST_CASE("empty entry imports skip selection indexes") {
    const std::vector<ModulePath> modules{
        {"/packages/app/helper.vj", "project/helper.vj"},
    };
    const std::vector<std::string> imports;
    const CountingModules counted{modules};
    const auto indexes = semantic_pack_entry_selection_indexes(
        "/packages/app/main.vj", counted, imports,
        [](const ModulePath& module) -> const std::string& { return module.path; },
        add_identity_aliases);

    REQUIRE_MESSAGE((indexes.modules_by_path.empty()), "empty entry imports produce no module path index");
    REQUIRE_MESSAGE((indexes.direct_paths.empty()), "empty entry imports produce no direct path aliases");
    REQUIRE_MESSAGE((counted.begin_calls == 0), "empty entry imports do not scan the authenticated module index");
}

TEST_CASE("requested imports share one module scan") {
    const std::vector<ModulePath> modules{
        {"/packages/app/helper.vj", "project/helper.vj"},
        {"/packages/shared/helper.vj", "project/routes/post.vj"},
        {"/packages/app/unrelated.vj", "project/routes/post.vj"},
        {"/packages/app/unused.vj", "project/unrelated.vj"},
    };
    const std::vector<std::string> imports{
        "./helper", "./missing", "./nested/helper", "../shared/helper", "./helper.vj", "helper",
        "routes/post",
    };
    const CountingModules counted{modules};
    const auto indexes = semantic_pack_entry_selection_indexes(
        "/packages/app/main.vj", counted, imports,
        [](const ModulePath& module) -> const std::string& { return module.path; },
        add_identity_aliases);

    const std::string key = "rel:/packages/app/main.vj|./helper";
    REQUIRE_MESSAGE((counted.begin_calls == 1), "requested imports build all selection indexes in one module-table scan");
    REQUIRE_MESSAGE((indexes.modules_by_path.size() == modules.size()), "requested imports retain the authenticated module path index");
    REQUIRE_MESSAGE((indexes.direct_paths.at(key) == "/packages/app/helper.vj"), "requested sibling import resolves within the entry directory");
    REQUIRE_MESSAGE((!indexes.direct_paths.contains("rel:/packages/app/main.vj|./missing")), "missing sibling remains on authoritative resolver fallback");
    REQUIRE_MESSAGE((!indexes.direct_paths.contains("rel:/packages/app/main.vj|./nested/helper")), "nested relative import remains on authoritative resolver fallback");
    REQUIRE_MESSAGE((!indexes.direct_paths.contains("rel:/packages/app/main.vj|../shared/helper")), "parent relative import remains on authoritative resolver fallback");
    REQUIRE_MESSAGE((!indexes.direct_paths.contains("rel:/packages/app/main.vj|./helper.vj")), "extension-bearing import retains the authoritative resolver path");
    REQUIRE_MESSAGE((indexes.direct_paths.at("routes/post").empty()), "ambiguous identity aliases remain resolver fallbacks");
}

TEST_CASE("ambiguous sibling import is left to resolver") {
    const std::vector<ModulePath> modules{
        {"/packages/app/helper.vj", "project/helper.vj"},
        {"/packages/app/helper", "project/helper"},
    };
    const std::vector<std::string> imports{"./helper"};
    const CountingModules counted{modules};
    const auto indexes = semantic_pack_entry_selection_indexes(
        "/packages/app/main.vj", counted, imports,
        [](const ModulePath& module) -> const std::string& { return module.path; },
        add_identity_aliases);

    const std::string key = "rel:/packages/app/main.vj|./helper";
    REQUIRE_MESSAGE((counted.begin_calls == 1), "ambiguous sibling aliases are handled in one module-table scan");
    REQUIRE_MESSAGE((!indexes.direct_paths.contains(key)), "ambiguous sibling alias is omitted from the fast index for resolver fallback");
}

TEST_CASE("authenticated indexes share validation and selection scan") {
    const std::vector<ModulePath> modules{
        {"/packages/app/helper.vj", "project/helper.vj"},
        {"/packages/lib/api.vj", "package/lib/api.vj"},
    };
    const std::vector<std::string> imports{"./helper", "helper", "lib/api"};
    const CountingModules counted{modules};
    const auto indexes = semantic_pack_authenticated_entry_selection_indexes(
        "/packages/app/main.vj", counted, imports,
        [](const ModulePath& module) -> const std::string& { return module.path; },
        [](const ModulePath& module) -> const std::string& { return module.identity; },
        add_identity_aliases);

    REQUIRE_MESSAGE((indexes.valid), "unique authenticated module identities and paths are accepted");
    REQUIRE_MESSAGE((counted.begin_calls == 1), "authentication and import-selection indexes share one module-table scan");
    REQUIRE_MESSAGE((indexes.identity_paths.at("project/helper.vj") == "/packages/app/helper.vj"), "authenticated identity mapping is retained for body ownership");
    REQUIRE_MESSAGE((indexes.modules_by_path.at("/packages/lib/api.vj") == 1), "authenticated path mapping is retained for closure resolution");
    REQUIRE_MESSAGE((indexes.direct_paths.at("rel:/packages/app/main.vj|./helper") ==
                "/packages/app/helper.vj"), "the shared scan retains direct sibling resolution");
    REQUIRE_MESSAGE((indexes.direct_paths.at("helper") == "/packages/app/helper.vj"), "requested project identity aliases resolve directly");
    REQUIRE_MESSAGE((!indexes.direct_paths.contains("lib/api")), "unsupported aliases remain on the resolver fallback");

    const std::vector<std::string> no_imports;
    const CountingModules empty_counted{modules};
    const auto empty_indexes = semantic_pack_authenticated_entry_selection_indexes(
        "/packages/app/main.vj", empty_counted, no_imports,
        [](const ModulePath& module) -> const std::string& { return module.path; },
        [](const ModulePath& module) -> const std::string& { return module.identity; },
        add_identity_aliases);
    REQUIRE_MESSAGE((empty_indexes.valid && empty_counted.begin_calls == 1), "empty entry imports still authenticate identities and paths in one scan");
    REQUIRE_MESSAGE((empty_indexes.identity_paths.size() == modules.size() &&
                empty_indexes.modules_by_path.empty()), "empty entry imports retain identity lookup without allocating a selection path index");

    const std::vector<ModulePath> duplicate_identity{
        {"/packages/a.vj", "project/shared.vj"},
        {"/packages/b.vj", "project/shared.vj"},
    };
    const CountingModules duplicate_identity_counted{duplicate_identity};
    const auto duplicate_identity_indexes =
        semantic_pack_authenticated_entry_selection_indexes(
            "/packages/app/main.vj", duplicate_identity_counted, imports,
            [](const ModulePath& module) -> const std::string& { return module.path; },
            [](const ModulePath& module) -> const std::string& { return module.identity; },
            add_identity_aliases);
    REQUIRE_MESSAGE((!duplicate_identity_indexes.valid), "duplicate authenticated module identities remain rejected");

    const std::vector<ModulePath> duplicate_path{
        {"/packages/shared.vj", "project/one.vj"},
        {"/packages/shared.vj", "project/two.vj"},
    };
    const CountingModules duplicate_path_counted{duplicate_path};
    const auto duplicate_path_indexes = semantic_pack_authenticated_entry_selection_indexes(
        "/packages/app/main.vj", duplicate_path_counted, imports,
        [](const ModulePath& module) -> const std::string& { return module.path; },
        [](const ModulePath& module) -> const std::string& { return module.identity; },
        add_identity_aliases);
    REQUIRE_MESSAGE((!duplicate_path_indexes.valid), "duplicate authenticated resolved paths remain rejected");
}

TEST_CASE("package namespace is not inferred from directory name") {
    const std::vector<ModulePath> modules{
        {"/packages/app/src/db/schemaTyped.vj", "project/src/db/schemaTyped.vj"},
    };
    const std::vector<std::string> imports{"vjblog/src/db/schemaTyped"};
    const auto indexes = semantic_pack_authenticated_entry_selection_indexes(
        "/packages/app/migrate.vj", modules, imports,
        [](const ModulePath& module) -> const std::string& { return module.path; },
        [](const ModulePath& module) -> const std::string& { return module.identity; },
        add_identity_aliases, "vjblog");

    REQUIRE_MESSAGE((indexes.valid), "authenticated package imports retain unique module identity");
    REQUIRE_MESSAGE((indexes.direct_paths.at("vjblog/src/db/schemaTyped") ==
                "/packages/app/src/db/schemaTyped.vj"), "manifest package name resolves imports when package and directory names differ");
}

TEST_CASE("unindexed application imports stay outside the pack resolver") {
    REQUIRE_MESSAGE((semantic_pack_defer_unindexed_entry_package_import(
                "vjblog/src/db/schemaTyped", "vjblog", false)), "an unindexed import owned by the authenticated application namespace is deferred");
    REQUIRE_MESSAGE((!semantic_pack_defer_unindexed_entry_package_import(
                "vjblog/src/db/schemaTyped", "vjblog", true)), "an indexed application module remains in the semantic-pack selection closure");
    REQUIRE_MESSAGE((!semantic_pack_defer_unindexed_entry_package_import(
                "vjblogger/src/db/schemaTyped", "vjblog", false)), "a package sharing the namespace prefix remains on canonical resolution");
    REQUIRE_MESSAGE((!semantic_pack_defer_unindexed_entry_package_import(
                "std/fs", "vjblog", false)), "standard-library imports remain on canonical resolution when not indexed");
    REQUIRE_MESSAGE((!semantic_pack_defer_unindexed_entry_package_import(
                "vjblog/src/db/schemaTyped", "", false)), "an unauthenticated package namespace cannot bypass resolution");
}

} // namespace

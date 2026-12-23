#include "doctest/doctest.h"

#include "../../../src/module/package_resolver.hpp"
#include "../../../src/module/semantic_pack_entry_import_index.hpp"
#include "../../../src/module/semantic_pack_type_marks.hpp"

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace {
namespace fs = std::filesystem;
struct Fixture {
    fs::path root;
    Fixture() {
        const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
        auto path = fs::temp_directory_path() / ("vj-root-owner-" + std::to_string(nonce));
        REQUIRE_MESSAGE((fs::create_directory(path)), "create unique fixture directory");
        root = fs::canonical(path);
    }
    ~Fixture() { std::error_code error; fs::remove_all(root, error); }
    void write(const fs::path& relative, const char* contents) {
        const auto target = root / relative;
        fs::create_directories(target.parent_path());
        std::ofstream file(target);
        file << contents;
        REQUIRE_MESSAGE((static_cast<bool>(file)), "write fixture file");
    }
    void package(const fs::path& relative, const char* name, const char* body) {
        const auto manifest = std::string("{\"manifestVersion\":1,\"name\":\"") + name +
            "\",\"version\":\"1.0.0\",\"entry\":\"index.vj\",\"exports\":{\".\":\"index.vj\"}}";
        write(relative / "vj.json", manifest.c_str());
        write(relative / "index.vj", body);
    }
};
TEST_CASE("root admission") {
    Fixture fixture;
    auto session = std::make_shared<VjPackageResolutionSession>();
    std::string result;
    const auto missing = (fixture.root / "missing").string();
    REQUIRE_MESSAGE((!session->admit_root(missing.c_str(), result)), "missing root rejected");
    fs::create_directory(missing);
    REQUIRE_MESSAGE((session->admit_root(missing.c_str(), result)), "failed root admission remains retryable");
    REQUIRE_MESSAGE((result == fs::canonical(missing).string()), "canonical root returned");
    auto borrowed_owner = session;
    session.reset();
    REQUIRE_MESSAGE((borrowed_owner->admit_root(missing.c_str(), result)), "shared owner survives original handle");
    fixture.write("notDirectory", "x");
    REQUIRE_MESSAGE((!borrowed_owner->admit_root((fixture.root / "notDirectory").c_str(), result)), "file is not a root");
    REQUIRE_MESSAGE((!borrowed_owner->admit_root((fixture.root / "Missing").c_str(), result)), "wrong root case rejected");
    REQUIRE_MESSAGE((!borrowed_owner->admit_root(nullptr, result)), "null root rejected");
    REQUIRE_MESSAGE((!borrowed_owner->admit_root("", result)), "empty root rejected");
    // End the first session before changing topology; a new session must admit afresh.
    borrowed_owner.reset();
    fs::remove(missing);
    VjPackageResolutionSession independent;
    REQUIRE_MESSAGE((!independent.admit_root(missing.c_str(), result)), "no admission leaks into a new session");
}
TEST_CASE("manifest schema") {
    VjPackageManifest value;
    std::string error;
    const char* valid = R"({"manifestVersion":1,"name":"app","version":"1.0.0","entry":"index.vj","exports":{".":"index.vj"},"dependencies":{"blue":{"path":"../blue"}}})";
    REQUIRE_MESSAGE((vj_package_manifest_parse(valid, value, error)), "valid manifest parsed");
    REQUIRE_MESSAGE((value.dependencies.at("blue") == "../blue"), "declared binding retained");
    const char* checked = R"({"manifestVersion":1,"name":"app","version":"1.0.0","entry":"index.vj","exports":{".":"index.vj"},"dependencies":{"blue":{"path":"../blue"}},"checked":{"interface":"interfaces/provider.vjsi","program":"programs/provider.vjp"}})";
    REQUIRE_MESSAGE((vj_package_manifest_parse(checked, value, error)), "paired checked products parsed");
    REQUIRE_MESSAGE((value.checked_interface == "interfaces/provider.vjsi" && value.checked_program == "programs/provider.vjp"), "separate declared directories retained");
    const char* invalid[] = {
        R"({"manifestVersion":1,"manifestVersion":1,"workspace":{"members":[]}})",
        R"({"manifestVersion":1,"workspace":{"members":[]},"checked":{"interface":"a.vjsi","program":"a.vjp"}})",
        R"({"manifestVersion":1,"name":"app","version":"1","entry":"index.vj","exports":{},"checked":{"interface":"a.vjsi"}})",
        R"({"manifestVersion":1,"name":"app","version":"1","entry":"index.vj","exports":{},"checked":{"interface":"../a.vjsi","program":"a.vjp"}})",
        R"({"manifestVersion":1,"name":"app","version":"1","entry":"index.vj","exports":{},"checked":{"interface":"a.vjsi","program":"/a.vjp"}})",
        R"({"manifestVersion":1,"name":"app","version":"1","entry":"index.vj","exports":{},"checked":{"interface":"a.vjsi","program":"a.vjp","other":"x"}})",
        R"({"manifestVersion":1,"manifest\u0056ersion":1,"workspace":{"members":[]}})",
        R"({"manifestVersion":2,"workspace":{"members":[]}})",
        R"({"manifestVersion":1,"workspace":{"members":[]}} trailing)",
        R"({"manifestVersion":1,"workspace":{"members":["../escape"]}})",
        R"({"manifestVersion":1,"workspace":{"members":["app","app"]}})",
        R"({"manifestVersion":1,"name":"std","version":"1","entry":"index.vj","exports":{}})",
        R"({"manifestVersion":1,"name":"app","version":"1","main":"index.vj","exports":{}})",
        R"({"manifestVersion":1,"name":"app","version":"1","entry":"index.vj","exports":{".":"../escape.vj"}})",
        R"({"manifestVersion":1,"name":"app","version":"1","entry":"index.vj","exports":{},"dependencies":{"blue":{"path":"../blue","main":"index.vj"}}})"
    };
    for (auto* input : invalid) {
        REQUIRE_MESSAGE((!vj_package_manifest_parse(input, value, error)), "invalid manifest rejected");
        REQUIRE_MESSAGE((value.name == "app" && value.dependencies.at("blue") == "../blue"), "failed parse preserves admission");
    }
    REQUIRE_MESSAGE((!vj_package_manifest_parse(std::string(1024 * 1024 + 1, ' '), value, error)), "manifest byte bound");
}
TEST_CASE("resolution contract") {
    Fixture fixture;
    fixture.write("vj.json", R"({"manifestVersion":1,"workspace":{"members":["app","blue","red"]}})");
    fixture.package("blue", "blue", "blue source");
    fixture.package("red", "red", "red source");
    fixture.write("app/vj.json", R"({"manifestVersion":1,"name":"app","version":"1.0.0","entry":"entry.vj","exports":{".":"entry.vj"},"dependencies":{"blue":{"path":"../blue"},"red":{"path":"../red"}}})");
    fixture.write("app/entry.vj", "entry");
    fixture.write("app/helper.vj", "helper");
    fixture.write("blue/private.vj", "private");
    fixture.package("app/node_modules/hidden", "hidden", "unauthorized");
    const auto root = fixture.root.string();
    const auto entry = (fixture.root / "app/entry.vj").string();
    const char* search[] = {"blue", "app/node_modules"};
    VjPackageResolutionSession owner;
    const VjPackageResolverConfig config{root.c_str(), search, 2, &owner};
    char output[4096]{};
    REQUIRE_MESSAGE((vj_package_resolve(&config, "blue", entry.c_str(), output, sizeof(output))), "declared blue resolves");
    REQUIRE_MESSAGE((output == (fixture.root / "blue/index.vj").string()), "exact blue owner");
    REQUIRE_MESSAGE((vj_package_resolve(&config, "red", entry.c_str(), output, sizeof(output))), "declared red resolves");
    REQUIRE_MESSAGE((output == (fixture.root / "red/index.vj").string()), "exact red owner");
    REQUIRE_MESSAGE((vj_package_resolve(&config, "app", entry.c_str(), output, sizeof(output))), "self export resolves");
    REQUIRE_MESSAGE((vj_package_resolve(&config, "./helper", entry.c_str(), output, sizeof(output))), "private helper resolves");
    for (auto* input : {"hidden", "blue/private", "../blue/private.vj", "Blue", "blue/../private", "@broken"})
        REQUIRE_MESSAGE((!vj_package_resolve(&config, input, entry.c_str(), output, sizeof(output))), "unauthorized path rejected");
    REQUIRE_MESSAGE((!vj_package_resolve(&config, (fixture.root / "blue/private.vj").c_str(), entry.c_str(), output, sizeof(output))), "absolute import rejected");
    fs::create_symlink(fixture.root / "blue/private.vj", fixture.root / "app/link.vj");
    REQUIRE_MESSAGE((!vj_package_resolve(&config, "./link.vj", entry.c_str(), output, sizeof(output))), "symlink escape rejected");
    fixture.package("app/nested", "nested", "nested source");
    REQUIRE_MESSAGE((!vj_package_resolve(&config, "./nested/index.vj", entry.c_str(), output, sizeof(output))), "nested package escape rejected");
    char small[] = {'a','b','c','d'};
    REQUIRE_MESSAGE((!vj_package_resolve(&config, "blue", entry.c_str(), small, sizeof(small))), "small output rejected");
    REQUIRE_MESSAGE((std::string(small, sizeof(small)) == "abcd"), "output intact on failure");
    std::atomic<bool> passed{true};
    std::vector<std::thread> threads;
    for (int worker = 0; worker < 8; ++worker) threads.emplace_back([&] {
        for (int iteration = 0; iteration < 100; ++iteration) {
            char result[4096];
            if (!vj_package_resolve(&config, "blue", entry.c_str(), result, sizeof(result)) ||
                result != (fixture.root / "blue/index.vj").string()) passed.store(false);
        }
    });
    for (auto& thread : threads) thread.join();
    REQUIRE_MESSAGE((passed.load()), "immutable bindings under 800 concurrent resolutions");
}
TEST_CASE("declared checked exports resolve logical paths without source") {
    Fixture fixture;
    fixture.write("app/vj.json", R"({"manifestVersion":1,"name":"app","version":"1.0.0","entry":"entry.vj","exports":{".":"entry.vj"},"dependencies":{"provider":{"path":"../provider"}}})");
    fixture.write("app/entry.vj", "entry");
    fixture.write("provider/vj.json", R"({"manifestVersion":1,"name":"provider","version":"1.0.0","entry":"src/factory.vj","exports":{".":"src/core.vj","./extras":"src/extras.vj"},"checked":{"interface":"interfaces/provider.vjsi","program":"programs/provider.vjp"}})");
    fixture.write("provider/interfaces/provider.vjsi", "interface");
    fixture.write("provider/programs/provider.vjp", "program");
    const auto root = fixture.root.string();
    const auto importer = (fixture.root / "app/entry.vj").string();
    VjPackageResolutionSession session;
    const VjPackageResolverConfig config{root.c_str(), nullptr, 0, &session};
    char output[4096];
    REQUIRE_MESSAGE((vj_package_resolve(&config, "provider", importer.c_str(), output, sizeof(output))),
                    "declared checked root resolves to a logical module");
    const auto logical_importer = (fixture.root / "provider/src/core.vj").string();
    REQUIRE_MESSAGE((output == logical_importer), "root identity retained");
    REQUIRE_MESSAGE((vj_package_resolve(&config, "provider/extras", importer.c_str(), output, sizeof(output))),
                    "declared checked subpath resolves to a logical module");
    REQUIRE_MESSAGE((output == (fixture.root / "provider/src/extras.vj").string()), "subpath identity retained");
    REQUIRE_MESSAGE((vj_package_resolve(&config, "./extras.vj", logical_importer.c_str(), output, sizeof(output))),
                    "checked module resolves an internal relative import");
    REQUIRE_MESSAGE((output == (fixture.root / "provider/src/extras.vj").string()),
                    "internal import stays in the declared provider");
    REQUIRE_MESSAGE((!vj_package_resolve(&config, "../../app/entry.vj", logical_importer.c_str(),
                                         output, sizeof(output))), "internal import cannot escape provider");
    REQUIRE_MESSAGE((!vj_package_resolve(&config, "provider/private", importer.c_str(), output, sizeof(output))),
                    "undeclared subpath stays private");
    fs::remove(fixture.root / "provider/programs/provider.vjp");
    REQUIRE_MESSAGE((!vj_package_resolve(&config, "provider", importer.c_str(), output, sizeof(output))),
                    "missing checked program cannot resolve a logical module");
}
TEST_CASE("boundary failures and standalone") {
    Fixture fixture;
    fixture.write("entry.vj", "entry");
    fixture.write("sub/helper.vj", "helper");
    fixture.write("sibling.vj", "sibling");
    VjPackageResolutionSession owner;
    const VjPackageResolverConfig config{nullptr, nullptr, 0, &owner};
    const auto entry = (fixture.root / "entry.vj").string();
    const auto helper = (fixture.root / "sub/helper.vj").string();
    char output[4096];
    REQUIRE_MESSAGE((vj_package_resolve(&config, entry.c_str(), nullptr, output, sizeof(output))), "standalone entry admitted");
    REQUIRE_MESSAGE((vj_package_resolve(&config, "./sub/helper.vj", entry.c_str(), output, sizeof(output))), "standalone helper admitted");
    REQUIRE_MESSAGE((vj_package_resolve(&config, "../sibling.vj", helper.c_str(), output, sizeof(output))), "stable standalone entry authority");
    Fixture outside;
    outside.write("unrelated.vj", "unrelated");
    const auto unrelated = (outside.root / "unrelated.vj").string();
    REQUIRE_MESSAGE((!vj_package_resolve(&config, unrelated.c_str(), nullptr, output, sizeof(output))), "second outside entry rejected");
    const auto into_root = fs::relative(fixture.root / "sibling.vj", outside.root).string();
    REQUIRE_MESSAGE((!vj_package_resolve(&config, into_root.c_str(), unrelated.c_str(), output, sizeof(output))), "outside importer rejected");
    fixture.write("sub/vj.json", "malformed JSON");
    REQUIRE_MESSAGE((!vj_package_resolve(&config, "../sibling.vj", helper.c_str(), output, sizeof(output))), "malformed nearest manifest is terminal");
    fs::remove(fixture.root / "sub/vj.json");
    fs::create_symlink(fixture.root / "missing-manifest", fixture.root / "sub/vj.json");
    REQUIRE_MESSAGE((!vj_package_resolve(&config, "../sibling.vj", helper.c_str(), output, sizeof(output))), "dangling nearest manifest is terminal");
}
TEST_CASE("semantic pack type marks") {
    SemanticPackTypeMarks marks(3);
    const auto first = marks.begin_record();
    REQUIRE_MESSAGE((marks.mark_once(1, first)), "first type ID marked");
    REQUIRE_MESSAGE((!marks.mark_once(1, first)), "duplicate type ID rejected in record");
    REQUIRE_MESSAGE((marks.mark_once(3, first)), "last type ID marked");
    REQUIRE_MESSAGE((!marks.mark_once(0, first)), "zero type ID rejected");
    REQUIRE_MESSAGE((!marks.mark_once(4, first)), "out-of-range type ID rejected");
    REQUIRE_MESSAGE((!marks.mark_once(2, 0)), "invalid record generation rejected");

    const auto second = marks.begin_record();
    REQUIRE_MESSAGE((second != first), "record generation advances");
    REQUIRE_MESSAGE((!marks.mark_once(2, first)), "stale record generation rejected");
    REQUIRE_MESSAGE((marks.mark_once(1, second)), "type ID can be marked in next record");
    REQUIRE_MESSAGE((!marks.mark_once(1, second)), "duplicate rejected in next record");
    REQUIRE_MESSAGE((marks.mark_once(3, second)), "next record maintains independent marks");
}
TEST_CASE("semantic pack entry import index contract") {
    struct ModulePath { std::string path; };
    const std::vector<ModulePath> modules{
        {"/tmp/app/main.vj"}, {"/tmp/app/users.vj"}, {"/tmp/app/posts.vj"},
        {"/tmp/other/users.vj"}, {"/tmp/app/nested/comments.vj"},
    };
    const std::vector<std::string> imports{
        "./users", "./missing", "./nested/comments", "../other/users", "./users.vj", "posts",
    };
    const auto indexed = semantic_pack_entry_import_index(
        "/tmp/app/main.vj", modules, imports,
        [](const ModulePath& module) -> const std::string& { return module.path; });
    REQUIRE_MESSAGE((indexed.size() == 1), "only an imported direct sibling is indexed");
    REQUIRE_MESSAGE((indexed.at("rel:/tmp/app/main.vj|./users") == "/tmp/app/users.vj"), "extensionless direct sibling resolves to indexed canonical path");
    REQUIRE_MESSAGE((!indexed.contains("rel:/tmp/app/main.vj|./missing")), "missing sibling remains on authoritative resolver fallback");
    REQUIRE_MESSAGE((!indexed.contains("rel:/tmp/app/main.vj|./nested/comments")), "nested relative import remains on authoritative resolver fallback");
    REQUIRE_MESSAGE((!indexed.contains("rel:/tmp/app/main.vj|../other/users")), "parent relative import remains on authoritative resolver fallback");
    REQUIRE_MESSAGE((!indexed.contains("rel:/tmp/app/main.vj|./users.vj")), "extension-bearing import retains previous resolver path");

    auto ambiguous_modules = modules;
    ambiguous_modules.push_back({"/tmp/app/users"});
    const auto ambiguous = semantic_pack_entry_import_index(
        "/tmp/app/main.vj", ambiguous_modules, imports,
        [](const ModulePath& module) -> const std::string& { return module.path; });
    REQUIRE_MESSAGE((ambiguous.contains("rel:/tmp/app/main.vj|./users") &&
                ambiguous.at("rel:/tmp/app/main.vj|./users").empty()), "ambiguous sibling alias is retained as resolver fallback");
}
TEST_CASE("semantic pack identity import aliases") {
    std::map<std::string, std::string> aliases;
    auto add = [&](const std::string& key, const std::string& path) {
        const auto [found, inserted] = aliases.emplace(key, path);
        if (!inserted && found->second != path) found->second.clear();
    };
    semantic_pack_add_identity_import_aliases("std/http/router.vj", "/stdlib/http/router.vj", "blog", add);
    semantic_pack_add_identity_import_aliases("package/express/appServer.vj", "/pkg/appServer.vj", "blog", add);
    semantic_pack_add_identity_import_aliases("project/routes/post.vj", "/blog/routes/post.vj", "blog", add);
    semantic_pack_add_identity_import_aliases("project/routes/post.vj", "/other/routes/post.vj", "blog", add);
    semantic_pack_add_identity_import_aliases("foreign/routes.vj", "/foreign/routes.vj", "blog", add);
    REQUIRE_MESSAGE((aliases.at("std/http/router") == "/stdlib/http/router.vj"), "stdlib slash alias retained");
    REQUIRE_MESSAGE((aliases.at("std.http.router") == "/stdlib/http/router.vj"), "stdlib dotted alias retained");
    REQUIRE_MESSAGE((aliases.at("vj-express/appServer") == "/pkg/appServer.vj"), "VJ Express alias retained");
    REQUIRE_MESSAGE((aliases.at("express/appServer") == "/pkg/appServer.vj"), "Express alias retained");
    REQUIRE_MESSAGE((aliases.at("routes/post").empty()), "ambiguous project alias remains resolver fallback");
    REQUIRE_MESSAGE((aliases.at("blog/routes/post").empty()), "ambiguous namespaced alias remains resolver fallback");
    REQUIRE_MESSAGE((!aliases.contains("foreign/routes")), "unknown identity does not create an alias");
}

} // namespace

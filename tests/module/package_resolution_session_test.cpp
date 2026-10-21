#include "../../src/module/package_resolver.hpp"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace {
namespace fs = std::filesystem;
void require(bool condition, const char* message) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::abort();
    }
}
struct Fixture {
    fs::path root;
    Fixture() {
        const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
        auto path = fs::temp_directory_path() / ("vj-root-owner-" + std::to_string(nonce));
        require(fs::create_directory(path), "create unique fixture directory");
        root = fs::canonical(path);
    }
    ~Fixture() { std::error_code error; fs::remove_all(root, error); }
    void write(const fs::path& relative, const char* contents) {
        const auto target = root / relative;
        fs::create_directories(target.parent_path());
        std::ofstream file(target);
        file << contents;
        require(static_cast<bool>(file), "write fixture file");
    }
    void package(const fs::path& relative, const char* name, const char* body) {
        const auto manifest = std::string("{\"manifestVersion\":1,\"name\":\"") + name +
            "\",\"version\":\"1.0.0\",\"entry\":\"index.vj\",\"exports\":{\".\":\"index.vj\"}}";
        write(relative / "vj.json", manifest.c_str());
        write(relative / "index.vj", body);
    }
};
void root_admission() {
    Fixture fixture;
    auto session = std::make_shared<VjPackageResolutionSession>();
    std::string result;
    const auto missing = (fixture.root / "missing").string();
    require(!session->admit_root(missing.c_str(), result), "missing root rejected");
    fs::create_directory(missing);
    require(session->admit_root(missing.c_str(), result), "failed root admission remains retryable");
    require(result == fs::canonical(missing).string(), "canonical root returned");
    auto borrowed_owner = session;
    session.reset();
    require(borrowed_owner->admit_root(missing.c_str(), result), "shared owner survives original handle");
    fixture.write("notDirectory", "x");
    require(!borrowed_owner->admit_root((fixture.root / "notDirectory").c_str(), result), "file is not a root");
    require(!borrowed_owner->admit_root((fixture.root / "Missing").c_str(), result), "wrong root case rejected");
    require(!borrowed_owner->admit_root(nullptr, result), "null root rejected");
    require(!borrowed_owner->admit_root("", result), "empty root rejected");
    // End the first session before changing topology; a new session must admit afresh.
    borrowed_owner.reset();
    fs::remove(missing);
    VjPackageResolutionSession independent;
    require(!independent.admit_root(missing.c_str(), result), "no admission leaks into a new session");
    std::puts("PASS root admission, lifetime, retry and independent session");
}
void manifest_schema() {
    VjPackageManifest value;
    std::string error;
    const char* valid = R"({"manifestVersion":1,"name":"app","version":"1.0.0","entry":"index.vj","exports":{".":"index.vj"},"dependencies":{"blue":{"path":"../blue"}}})";
    require(vj_package_manifest_parse(valid, value, error), "valid manifest parsed");
    require(value.dependencies.at("blue") == "../blue", "declared binding retained");
    const char* checked = R"({"manifestVersion":1,"name":"app","version":"1.0.0","entry":"index.vj","exports":{".":"index.vj"},"dependencies":{"blue":{"path":"../blue"}},"checked":{"interface":"interfaces/provider.vjsi","program":"programs/provider.vjp"}})";
    require(vj_package_manifest_parse(checked, value, error), "paired checked products parsed");
    require(value.checked_interface == "interfaces/provider.vjsi" && value.checked_program == "programs/provider.vjp", "separate declared directories retained");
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
        require(!vj_package_manifest_parse(input, value, error), "invalid manifest rejected");
        require(value.name == "app" && value.dependencies.at("blue") == "../blue", "failed parse preserves admission");
    }
    require(!vj_package_manifest_parse(std::string(1024 * 1024 + 1, ' '), value, error), "manifest byte bound");
    std::puts("PASS strict manifest schema and transaction");
}
void resolution_contract() {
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
    require(vj_package_resolve(&config, "blue", entry.c_str(), output, sizeof(output)), "declared blue resolves");
    require(output == (fixture.root / "blue/index.vj").string(), "exact blue owner");
    require(vj_package_resolve(&config, "red", entry.c_str(), output, sizeof(output)), "declared red resolves");
    require(output == (fixture.root / "red/index.vj").string(), "exact red owner");
    require(vj_package_resolve(&config, "app", entry.c_str(), output, sizeof(output)), "self export resolves");
    require(vj_package_resolve(&config, "./helper", entry.c_str(), output, sizeof(output)), "private helper resolves");
    for (auto* input : {"hidden", "blue/private", "../blue/private.vj", "Blue", "blue/../private", "@broken"})
        require(!vj_package_resolve(&config, input, entry.c_str(), output, sizeof(output)), "unauthorized path rejected");
    require(!vj_package_resolve(&config, (fixture.root / "blue/private.vj").c_str(), entry.c_str(), output, sizeof(output)), "absolute import rejected");
    fs::create_symlink(fixture.root / "blue/private.vj", fixture.root / "app/link.vj");
    require(!vj_package_resolve(&config, "./link.vj", entry.c_str(), output, sizeof(output)), "symlink escape rejected");
    fixture.package("app/nested", "nested", "nested source");
    require(!vj_package_resolve(&config, "./nested/index.vj", entry.c_str(), output, sizeof(output)), "nested package escape rejected");
    char small[] = {'a','b','c','d'};
    require(!vj_package_resolve(&config, "blue", entry.c_str(), small, sizeof(small)), "small output rejected");
    require(std::string(small, sizeof(small)) == "abcd", "output intact on failure");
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
    require(passed.load(), "immutable bindings under 800 concurrent resolutions");
    std::puts("PASS package permissions, exact owners, private boundaries and concurrency");
}
void boundary_failures_and_standalone() {
    Fixture fixture;
    fixture.write("entry.vj", "entry");
    fixture.write("sub/helper.vj", "helper");
    fixture.write("sibling.vj", "sibling");
    VjPackageResolutionSession owner;
    const VjPackageResolverConfig config{nullptr, nullptr, 0, &owner};
    const auto entry = (fixture.root / "entry.vj").string();
    const auto helper = (fixture.root / "sub/helper.vj").string();
    char output[4096];
    require(vj_package_resolve(&config, entry.c_str(), nullptr, output, sizeof(output)), "standalone entry admitted");
    require(vj_package_resolve(&config, "./sub/helper.vj", entry.c_str(), output, sizeof(output)), "standalone helper admitted");
    require(vj_package_resolve(&config, "../sibling.vj", helper.c_str(), output, sizeof(output)), "stable standalone entry authority");
    Fixture outside;
    outside.write("unrelated.vj", "unrelated");
    const auto unrelated = (outside.root / "unrelated.vj").string();
    require(!vj_package_resolve(&config, unrelated.c_str(), nullptr, output, sizeof(output)), "second outside entry rejected");
    const auto into_root = fs::relative(fixture.root / "sibling.vj", outside.root).string();
    require(!vj_package_resolve(&config, into_root.c_str(), unrelated.c_str(), output, sizeof(output)), "outside importer rejected");
    fixture.write("sub/vj.json", "malformed JSON");
    require(!vj_package_resolve(&config, "../sibling.vj", helper.c_str(), output, sizeof(output)), "malformed nearest manifest is terminal");
    fs::remove(fixture.root / "sub/vj.json");
    fs::create_symlink(fixture.root / "missing-manifest", fixture.root / "sub/vj.json");
    require(!vj_package_resolve(&config, "../sibling.vj", helper.c_str(), output, sizeof(output)), "dangling nearest manifest is terminal");
    std::puts("PASS malformed/dangling boundaries and stable standalone root");
}

} // namespace
int main() {
    root_admission();
    manifest_schema();
    resolution_contract();
    boundary_failures_and_standalone();
    std::puts("All package resolution session checks passed.");
}

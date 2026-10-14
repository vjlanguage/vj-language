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
        const auto manifest = std::string("{\"name\":\"") + name + "\",\"main\":\"src/main.vj\"}";
        write(relative / "package.json", manifest.c_str());
        write(relative / "src/main.vj", body);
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
void resolution_contract() {
    Fixture fixture;
    fixture.package("node_modules/toy", "toy", "export func value() -> int { return 42; }");
    fixture.write("node_modules/toy/lib/child.vj", "export func value() -> int { return 7; }");
    fs::create_directory(fixture.root / "node_modules/toy/lib/directory.vj");
    fs::create_directory_symlink("toy", fixture.root / "node_modules/alias");
    fs::create_symlink("child.vj", fixture.root / "node_modules/toy/lib/link.vj");
    fs::create_directories(fixture.root / "node_modules/@scope");
    fs::create_directory_symlink("../toy", fixture.root / "node_modules/@scope/toy");
    const auto root = fixture.root.string();
    const auto entry = (fixture.root / "main.vj").string();
    const char* search[] = {"node_modules"};
    VjPackageResolutionSession owner;
    const VjPackageResolverConfig config{root.c_str(), search, 1, &owner};
    char output[4096]{};
    auto resolve = [&](const char* specifier) {
        return vj_package_resolve(&config, specifier, entry.c_str(), output, sizeof(output));
    };
    require(resolve("toy"), "package entry resolves");
    require(output == (fixture.root / "node_modules/toy/src/main.vj").string(), "entry output keeps spelling");
    require(resolve("toy/lib/child"), "subpath resolves with admitted root");
    const auto self_entry = (fixture.root / "node_modules/toy/src/caller.vj").string();
    fixture.write("node_modules/toy/src/caller.vj", "import child from \"toy/lib/child\";");
    require(vj_package_resolve(&config, "toy/lib/child", self_entry.c_str(), output, sizeof(output)), "self-package import resolves");
    require(output == (fixture.root / "node_modules/toy/lib/child.vj").string(), "self-package binds its ancestor root");
    require(!resolve("Toy"), "wrong package root case rejected");
    require(!resolve("toy/lib/Child"), "wrong child case rejected");
    require(!resolve("toy/Lib/child"), "wrong intermediate directory case rejected");
    require(!resolve("toy/lib/missing"), "missing child rejected");
    require(!resolve("toy/lib/directory"), "directory source rejected");
    require(!resolve("toy/../lib/child"), "parent traversal rejected");
    require(resolve("alias"), "symlink package root resolves");
    require(resolve("toy/lib/link"), "symlink source resolves");
    require(resolve("@scope/toy"), "scoped package resolves");
    require(!resolve(("toy/" + std::string(3000, 'x')).c_str()), "oversized source join rejected");
    char small[4] = {'a', 'b', 'c', 'd'};
    require(!vj_package_resolve(&config, "toy", entry.c_str(), small, sizeof(small)), "undersized output rejected");
    require(small[0] == 'a' && small[1] == 'b' && small[2] == 'c' && small[3] == 'd', "rejected output does not overwrite sentinels");
    require(!vj_package_resolve(&config, "toy", entry.c_str(), small, 0), "zero output capacity rejected");
    const auto enormous = root + "/" + std::string(3000, 'x');
    const VjPackageResolverConfig long_root{enormous.c_str(), search, 1, &owner};
    require(!vj_package_resolve(&long_root, "toy", nullptr, output, sizeof(output)), "oversized package root join rejected");
    const VjPackageResolverConfig standalone{root.c_str(), search, 1};
    require(vj_package_resolve(&standalone, "toy", entry.c_str(), output, sizeof(output)), "standalone uses same admission algorithm");
    std::puts("PASS root/suffix case, links, scoped imports, traversal and buffers");
}
void nearest_dependency() {
    Fixture fixture;
    fixture.package("node_modules/toy", "toy", "global source");
    fixture.package("app/node_modules/toy", "toy", "nearest source");
    fixture.write("node_modules/toy/missing.vj", "global-only source");
    const auto root = fixture.root.string();
    const auto entry = (fixture.root / "app/src/main.vj").string();
    const char* search[] = {"node_modules"};
    VjPackageResolutionSession owner;
    const VjPackageResolverConfig config{root.c_str(), search, 1, &owner};
    char output[4096]{};
    require(vj_package_resolve(&config, "toy", entry.c_str(), output, sizeof(output)), "nearest dependency resolves");
    require(output == (fixture.root / "app/node_modules/toy/src/main.vj").string(), "nearest package retains precedence");
    require(!vj_package_resolve(&config, "toy/missing", entry.c_str(), output, sizeof(output)), "missing nearest entry does not escape to another root");
    std::puts("PASS nearest dependency identity and missing-entry failure");
}
void concurrent_resolution() {
    Fixture fixture;
    fixture.package("node_modules/toy", "toy", "source");
    const auto root = fixture.root.string();
    const auto entry = (fixture.root / "main.vj").string();
    const auto expected = (fixture.root / "node_modules/toy/src/main.vj").string();
    const char* search[] = {"node_modules"};
    auto owner = std::make_shared<VjPackageResolutionSession>();
    std::atomic<bool> passed{true};
    std::atomic<bool> begin{false};
    std::vector<std::thread> threads;
    for (int worker = 0; worker < 8; ++worker) {
        threads.emplace_back([&, retained = owner] {
            while (!begin.load()) std::this_thread::yield();
            const VjPackageResolverConfig config{root.c_str(), search, 1, retained.get()};
            for (int iteration = 0; iteration < 100; ++iteration) {
                char output[4096]{};
                if (!vj_package_resolve(&config, "toy", entry.c_str(), output, sizeof(output)) || output != expected)
                    passed.store(false);
            }
        });
    }
    owner.reset();
    begin.store(true);
    for (auto& thread : threads) thread.join();
    require(passed.load(), "concurrent borrowers preserve identity and lifetime");
    std::puts("PASS eight concurrent borrowers and 800 resolutions");
}
} // namespace
int main() {
    root_admission();
    resolution_contract();
    nearest_dependency();
    concurrent_resolution();
    std::puts("All package resolution session checks passed.");
}

#include "doctest/doctest.h"
#include "runtime/fs_exists_entry.hpp"

#include <chrono>
#include <filesystem>
#include <string>

TEST_CASE("filesystem exists entry") {
    namespace fs = std::filesystem;
    fs::path const root = fs::temp_directory_path() /
        ("vj-fs-exists-entry-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    REQUIRE(fs::create_directory(root));
    struct RootCleanup {
        fs::path path;
        ~RootCleanup() {
            std::error_code error;
            fs::remove_all(path, error);
        }
    } cleanup{root};

    fs::path const existing = root / "existing";
    REQUIRE(fs::create_directory(existing));
    std::string const path = existing.string();
    CHECK_MESSAGE(vj::runtime::fs_exists_entry(path.c_str(), path.size()),
                  "a complete existing path must be reported as present");

    std::string embedded_nul_path = path;
    embedded_nul_path.push_back('\0');
    embedded_nul_path += "/missing";
    CHECK_MESSAGE(!vj::runtime::fs_exists_entry(
                      embedded_nul_path.c_str(), embedded_nul_path.size()),
                  "an embedded-NUL path must not report its existing prefix");
    CHECK_MESSAGE(!vj::runtime::fs_exists_entry("", 0), "an empty path must be rejected");
}

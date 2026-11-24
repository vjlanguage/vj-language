#include "doctest/doctest.h"
#include "runtime/fs_create_directory.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>

TEST_CASE("filesystem create directory") {
    namespace fs = std::filesystem;
    fs::path const root = fs::temp_directory_path() /
        ("vj-fs-create-directory-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    REQUIRE(fs::create_directory(root));
    struct RootCleanup {
        fs::path path;
        ~RootCleanup() {
            std::error_code error;
            fs::remove_all(path, error);
        }
    } cleanup{root};

    fs::path const directory = root / "directory";
    CHECK_MESSAGE((vj::runtime::fs_create_directory(directory.c_str()) &&
                   vj::runtime::fs_create_directory(directory.c_str()) &&
                   fs::is_directory(directory)),
                  "creating an existing directory must remain successful");

    fs::path const file = root / "file";
    {
        std::ofstream output(file);
        output << "preserve";
    }
    CHECK_MESSAGE((!vj::runtime::fs_create_directory(file.c_str()) &&
                   fs::is_regular_file(file)),
                  "an existing non-directory entry must not count as success");

    std::string const truncated_path = (root / "truncated").string();
    std::string embedded_nul_path = truncated_path;
    embedded_nul_path.push_back('\0');
    embedded_nul_path += "/child";
    CHECK_MESSAGE((!vj::runtime::fs_create_directory(
                       embedded_nul_path.c_str(), embedded_nul_path.size()) &&
                   !fs::exists(truncated_path)),
                  "embedded NUL bytes must be rejected without creating a truncated path");
}

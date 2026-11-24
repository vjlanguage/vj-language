#include "doctest/doctest.h"
#include "vj/native_filesystem.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <variant>

TEST_CASE("native_remove_file_operates_on_file_and_symlink_entries") {
#if defined(__unix__) || defined(__APPLE__)
    namespace fs = std::filesystem;
    using namespace vj::engine::cpp;

    const auto root = fs::temp_directory_path() /
        ("vj-native-remove-file-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    REQUIRE(fs::create_directory(root));
    struct RootCleanup {
        fs::path path;
        ~RootCleanup() {
            std::error_code error;
            fs::remove_all(path, error);
        }
    } cleanup{root};
    const auto call = [&](std::string_view path) {
        return native_filesystem_call(NativeFilesystemOperation::RemoveFile, root, path);
    };

    const auto directory = root / "directory";
    REQUIRE(fs::create_directory(directory));
    const auto directory_result = call("directory");
    REQUIRE(std::holds_alternative<bool>(directory_result));
    CHECK_FALSE(std::get<bool>(directory_result));
    CHECK(fs::is_directory(directory));

    const auto file = root / "file";
    {
        std::ofstream output(file, std::ios::binary);
        REQUIRE(output.good());
        output << "preserve target";
        REQUIRE(output.good());
    }
    fs::create_directory_symlink(directory, root / "directory-link");
    const auto directory_link_result = call("directory-link");
    REQUIRE(std::holds_alternative<bool>(directory_link_result));
    CHECK(std::get<bool>(directory_link_result));
    CHECK(fs::is_directory(directory));
    CHECK_FALSE(fs::exists(root / "directory-link"));

    fs::create_symlink(file, root / "file-link");
    const auto file_link_result = call("file-link");
    REQUIRE(std::holds_alternative<bool>(file_link_result));
    CHECK(std::get<bool>(file_link_result));
    CHECK(fs::is_regular_file(file));
    CHECK_FALSE(fs::exists(root / "file-link"));

    const auto file_result = call("file");
    REQUIRE(std::holds_alternative<bool>(file_result));
    CHECK(std::get<bool>(file_result));
    CHECK_FALSE(fs::exists(file));
#endif
}

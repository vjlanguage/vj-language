#include "doctest/doctest.h"
#include "vj/native_filesystem.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>

TEST_CASE("native_create_directory_returns_false_for_existing_file") {
    namespace fs = std::filesystem;
    using namespace vj::engine::cpp;

    const auto root = fs::temp_directory_path() /
        ("vj-native-create-directory-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    REQUIRE(fs::create_directory(root));
    struct RootCleanup {
        fs::path path;
        ~RootCleanup() {
            std::error_code error;
            fs::remove_all(path, error);
        }
    } cleanup{root};

    const auto file = root / "entry";
    {
        std::ofstream output(file, std::ios::binary);
        REQUIRE(output.good());
        output << "preserve";
        REQUIRE(output.good());
    }
    const auto result = native_filesystem_call(
        NativeFilesystemOperation::CreateDirectory, root, "entry");

    REQUIRE(std::holds_alternative<bool>(result));
    CHECK_FALSE(std::get<bool>(result));
    CHECK(fs::is_regular_file(file));
}

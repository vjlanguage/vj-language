#include "doctest/doctest.h"
#include "vj/native_filesystem.hpp"

#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>

TEST_CASE("native_read_text_rejects_invalid_utf8") {
    namespace fs = std::filesystem;
    using namespace vj::engine::cpp;

    const auto root = fs::temp_directory_path() /
        ("vj-native-read-text-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    REQUIRE(fs::create_directory(root));
    struct RootCleanup {
        fs::path path;
        ~RootCleanup() {
            std::error_code error;
            fs::remove_all(path, error);
        }
    } cleanup{root};

    const std::array<std::uint8_t, 2> invalid_utf8{0xc0, 0xaf};
    {
        std::ofstream output(root / "invalid.txt", std::ios::binary);
        REQUIRE(output.good());
        output.write(reinterpret_cast<const char*>(invalid_utf8.data()),
            static_cast<std::streamsize>(invalid_utf8.size()));
        REQUIRE(output.good());
    }
    {
        std::ofstream output(root / "valid.txt", std::ios::binary);
        REQUIRE(output.good());
        output << "valid \xE2\x9C\x93";
        REQUIRE(output.good());
    }

    const auto invalid = native_filesystem_call(
        NativeFilesystemOperation::ReadText, root, "invalid.txt");
    REQUIRE(std::holds_alternative<std::error_code>(invalid));
    CHECK(std::get<std::error_code>(invalid) ==
        std::make_error_code(std::errc::illegal_byte_sequence));

    const auto valid = native_filesystem_call(
        NativeFilesystemOperation::ReadText, root, "valid.txt");
    REQUIRE(std::holds_alternative<std::string>(valid));
    CHECK(std::get<std::string>(valid) == "valid \xE2\x9C\x93");
}

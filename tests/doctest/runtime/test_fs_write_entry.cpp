#include "doctest/doctest.h"
#include "runtime/fs_write_entry.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace {

std::string read_file(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

}  // namespace

TEST_CASE("filesystem write entry") {
    namespace fs = std::filesystem;
    fs::path const root = fs::temp_directory_path() /
        ("vj-fs-write-entry-" + std::to_string(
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
    {
        std::ofstream output(existing, std::ios::binary);
        output << "original";
    }
    std::string const path = existing.string();
    std::string embedded_nul_path = path;
    embedded_nul_path.push_back('\0');
    embedded_nul_path += "/unexpected";
    CHECK_MESSAGE(!vj::runtime::fs_write_entry(
                      embedded_nul_path.c_str(), embedded_nul_path.size(), "bad", 3, false),
                  "write must reject an embedded-NUL path");
    CHECK_MESSAGE(!vj::runtime::fs_write_entry(
                      embedded_nul_path.c_str(), embedded_nul_path.size(), "bad", 3, true),
                  "append must reject an embedded-NUL path");
    CHECK_MESSAGE(read_file(existing) == "original",
                  "invalid paths must not truncate into an existing file");

    fs::path const output = root / "output";
    std::string const output_path = output.string();
    CHECK_MESSAGE(vj::runtime::fs_write_entry(
                      output_path.c_str(), output_path.size(), "alpha", 5, false),
                  "write must accept a valid path");
    CHECK_MESSAGE(vj::runtime::fs_write_entry(
                      output_path.c_str(), output_path.size(), "-beta", 5, true),
                  "append must accept a valid path");
    CHECK_MESSAGE(read_file(output) == "alpha-beta",
                  "valid write and append operations must preserve their byte content");

    std::string const binary_payload("a\0b", 3);
    fs::path const binary_output = root / "binary-output";
    std::string const binary_output_path = binary_output.string();
    CHECK_MESSAGE(vj::runtime::fs_write_entry(
                      binary_output_path.c_str(), binary_output_path.size(),
                      binary_payload.data(), binary_payload.size(), false),
                  "write must accept an embedded-NUL content byte");
    CHECK_MESSAGE(read_file(binary_output) == binary_payload,
                  "write must preserve embedded NUL bytes in file content");
}

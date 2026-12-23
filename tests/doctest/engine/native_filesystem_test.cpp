#include "vj/native_filesystem.hpp"
#include <array>
#include "doctest/doctest.h"
#include <fstream>
#include <iterator>
#include <thread>
#if defined(__unix__) || defined(__APPLE__)
#include <unistd.h>
#endif
using namespace vj::engine::cpp;
TEST_CASE("native filesystem operations and detached worker results") {
#if defined(__unix__) || defined(__APPLE__)
    auto root = std::filesystem::canonical(std::filesystem::temp_directory_path()) /
        ("vj-native-filesystem-" + std::to_string(::getpid()));
    REQUIRE(!std::filesystem::exists(root));
    std::filesystem::create_directory(root);
    struct Cleanup { std::filesystem::path path; ~Cleanup() { std::error_code error;
        std::filesystem::remove_all(path, error); } } cleanup{root};
    using O = NativeFilesystemOperation;
    auto call = [&](O op, std::string_view path, std::span<const std::uint8_t> bytes = {}) {
        return native_filesystem_call(op, root, path, bytes);
    };
    REQUIRE(!std::get<bool>(call(O::Exists, "missing")));
    REQUIRE(std::get<bool>(call(O::RemoveFile, "missing")));
    REQUIRE(std::holds_alternative<std::error_code>(call(O::Metadata, "missing")));
    REQUIRE(std::holds_alternative<std::error_code>(call(O::Exists, "")));
    REQUIRE(std::holds_alternative<std::error_code>(call(O::Exists, std::string("bad\0tail",8))));
    REQUIRE(std::get<std::string>(call(O::AbsolutePath, "a/../b")) == (root / "b").string());
    REQUIRE(std::get<bool>(call(O::CreateDirectory, "dir")));
    REQUIRE(std::get<bool>(call(O::CreateDirectory, "dir")));
    REQUIRE(std::get<bool>(call(O::IsDirectory, "dir")));
    REQUIRE(!std::get<bool>(call(O::IsFile, "dir")));
    REQUIRE_FALSE(std::get<bool>(call(O::RemoveFile, "dir")));
    const std::array<std::uint8_t,4> payload{0, 42, 0, 255};
    REQUIRE(std::get<bool>(call(O::WriteBytesNew, "file", payload)));
    REQUIRE(std::get<std::vector<std::uint8_t>>(
        native_filesystem_call(O::ReadBytes, root, "file", {}, 4)) ==
        std::vector<std::uint8_t>(payload.begin(), payload.end()));
    REQUIRE(std::get<std::error_code>(
        native_filesystem_call(O::ReadBytes, root, "file", {}, 3)) ==
        std::make_error_code(std::errc::value_too_large));
    REQUIRE(std::holds_alternative<std::error_code>(
        native_filesystem_call(O::ReadBytes, root, "dir", {}, 4)));
    REQUIRE(!std::get<bool>(call(O::WriteBytesNew, "file", {})));
    auto metadata = std::get<NativeFileMetadata>(call(O::Metadata, "file"));
    REQUIRE((metadata.is_file && !metadata.is_directory && metadata.length == 4));
    std::ifstream stream(root / "file", std::ios::binary);
    std::string copied((std::istreambuf_iterator<char>(stream)), {});
    REQUIRE((copied.size() == 4 && static_cast<unsigned char>(copied[3]) == 255));
    stream.close();
    std::filesystem::create_symlink(root / "file", root / "link");
    REQUIRE(std::get<bool>(call(O::IsFile, "link")));
    REQUIRE(std::get<std::string>(call(O::Canonicalize, "link")) == (root / "file").string());
    REQUIRE(std::get<bool>(call(O::RemoveFile, "link")));
    REQUIRE(std::filesystem::exists(root / "file"));
    REQUIRE(std::get<bool>(call(O::WriteBytes, "file")));
    REQUIRE(std::get<NativeFileMetadata>(call(O::Metadata, "file")).length == 0);
    // These worker threads operate detached bytes and native outputs only.
    struct WorkerResult {
        bool created = false;
        std::int64_t metadata_length = -1;
        bool removed = false;
        std::int64_t detached_length = -1;
    };
    std::array<WorkerResult,4> worker_results{};
    std::array<std::thread,4> threads;
    for (std::size_t i = 0; i < threads.size(); ++i) threads[i] = std::thread([&,i] {
        const auto name = "worker" + std::to_string(i);
        auto created = call(O::WriteBytesNew, name, payload);
        worker_results[i].created = std::holds_alternative<bool>(created) && std::get<bool>(created);
        auto result = call(O::Metadata, name);
        if (const auto* metadata = std::get_if<NativeFileMetadata>(&result))
            worker_results[i].metadata_length = metadata->length;
        auto removed = call(O::RemoveFile, name);
        worker_results[i].removed = std::holds_alternative<bool>(removed) && std::get<bool>(removed);
        // Detached metadata survives deletion.
        if (const auto* metadata = std::get_if<NativeFileMetadata>(&result))
            worker_results[i].detached_length = metadata->length;
    });
    for (auto& thread : threads) thread.join();
    for (const auto& result : worker_results) {
        REQUIRE(result.created);
        REQUIRE(result.metadata_length == 4);
        REQUIRE(result.removed);
        REQUIRE(result.detached_length == 4);
    }
    REQUIRE(std::get<bool>(call(O::RemoveFile, "file")));
#endif
}

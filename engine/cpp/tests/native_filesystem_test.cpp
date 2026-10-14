#include "vj/native_filesystem.hpp"
#include <array>
#include <cassert>
#include <fstream>
#include <iterator>
#include <thread>
#if defined(__unix__) || defined(__APPLE__)
#include <unistd.h>
#endif
using namespace vj::engine::cpp;
int main() {
#if defined(__unix__) || defined(__APPLE__)
    auto root = std::filesystem::canonical(std::filesystem::temp_directory_path()) /
        ("vj-native-filesystem-" + std::to_string(::getpid()));
    assert(!std::filesystem::exists(root));
    std::filesystem::create_directory(root);
    struct Cleanup { std::filesystem::path path; ~Cleanup() { std::error_code error;
        std::filesystem::remove_all(path, error); } } cleanup{root};
    using O = NativeFilesystemOperation;
    auto call = [&](O op, std::string_view path, std::span<const std::uint8_t> bytes = {}) {
        return native_filesystem_call(op, root, path, bytes);
    };
    assert(!std::get<bool>(call(O::Exists, "missing")));
    assert(std::get<bool>(call(O::RemoveFile, "missing")));
    assert(std::holds_alternative<std::error_code>(call(O::Metadata, "missing")));
    assert(std::holds_alternative<std::error_code>(call(O::Exists, "")));
    assert(std::holds_alternative<std::error_code>(call(O::Exists, std::string("bad\0tail",8))));
    assert(std::get<std::string>(call(O::AbsolutePath, "a/../b")) == (root / "b").string());
    assert(std::get<bool>(call(O::CreateDirectory, "dir")));
    assert(std::get<bool>(call(O::CreateDirectory, "dir")));
    assert(std::get<bool>(call(O::IsDirectory, "dir")));
    assert(!std::get<bool>(call(O::IsFile, "dir")));
    assert(std::holds_alternative<std::error_code>(call(O::RemoveFile, "dir")));
    const std::array<std::uint8_t,4> payload{0, 42, 0, 255};
    assert(std::get<bool>(call(O::WriteBytesNew, "file", payload)));
    assert(!std::get<bool>(call(O::WriteBytesNew, "file", {})));
    auto metadata = std::get<NativeFileMetadata>(call(O::Metadata, "file"));
    assert(metadata.is_file && !metadata.is_directory && metadata.length == 4);
    std::ifstream stream(root / "file", std::ios::binary);
    std::string copied((std::istreambuf_iterator<char>(stream)), {});
    assert(copied.size() == 4 && static_cast<unsigned char>(copied[3]) == 255);
    stream.close();
    std::filesystem::create_symlink(root / "file", root / "link");
    assert(std::get<bool>(call(O::IsFile, "link")));
    assert(std::get<std::string>(call(O::Canonicalize, "link")) == (root / "file").string());
    assert(std::get<bool>(call(O::RemoveFile, "link")));
    assert(std::filesystem::exists(root / "file"));
    assert(std::get<bool>(call(O::WriteBytes, "file")));
    assert(std::get<NativeFileMetadata>(call(O::Metadata, "file")).length == 0);
    // These worker threads operate detached bytes and native outputs only.
    std::array<std::thread,4> threads;
    for (std::size_t i = 0; i < threads.size(); ++i) threads[i] = std::thread([&,i] {
        const auto name = "worker" + std::to_string(i);
        assert(std::get<bool>(call(O::WriteBytesNew, name, payload)));
        auto result = call(O::Metadata, name);
        assert(std::get<NativeFileMetadata>(result).length == 4);
        assert(std::get<bool>(call(O::RemoveFile, name)));
        // Detached metadata survives deletion.
        assert(std::get<NativeFileMetadata>(result).length == 4);
    });
    for (auto& thread : threads) thread.join();
    assert(std::get<bool>(call(O::RemoveFile, "file")));
#endif
}

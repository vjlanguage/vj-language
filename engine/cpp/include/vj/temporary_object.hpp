#pragma once
#include <cerrno>
#include <filesystem>
#include <string>
#include <string_view>
#if defined(_WIN32)
#include <windows.h>
#else
#include <unistd.h>
#include <cstdlib>
#endif

namespace vj::engine::cpp {
// Exclusive temporary-file creation and cleanup do not require a compiler.
class TemporaryObject final {
public:
    TemporaryObject(std::string_view prefix, std::string& error) {
        std::error_code failure;
        const auto directory = std::filesystem::temp_directory_path(failure);
        if (failure) { error = "cannot locate temporary directory: " + failure.message(); return; }
#if defined(_WIN32)
        wchar_t filename[MAX_PATH]{};
        if (!GetTempFileNameW(directory.c_str(), L"vj", 0, filename)) {
            error = "cannot create temporary object: Windows error " + std::to_string(GetLastError()); return;
        }
        try { path_ = std::filesystem::path(filename).string(); }
        catch (...) { DeleteFileW(filename); throw; }
        (void)prefix;
#else
        path_ = (directory / (std::string(prefix) + "-XXXXXX")).string();
        const auto descriptor = mkstemp(path_.data());
        if (descriptor < 0) {
            const auto saved = errno; path_.clear();
            error = "cannot create temporary object: " + std::error_code(saved, std::generic_category()).message(); return;
        }
        close(descriptor);
#endif
        error.clear();
    }
    ~TemporaryObject() {
        if (!path_.empty()) { std::error_code ignored; std::filesystem::remove(path_, ignored); }
    }
    TemporaryObject(const TemporaryObject&) = delete;
    TemporaryObject& operator=(const TemporaryObject&) = delete;
    explicit operator bool() const noexcept { return !path_.empty(); }
    const std::string& path() const noexcept { return path_; }
private:
    std::string path_;
};
} // namespace vj::engine::cpp

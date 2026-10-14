#pragma once

/**
 * @file io_view.hpp
 * @brief C++20 views and ownership contracts for runtime file handles.
 */

#include "vj/io.hpp"

#include <cstddef>
#include <string_view>
#include <type_traits>
#include <utility>

namespace vj {

/** Non-owning access to a file handle owned by a FileGuard or another owner. */
class FileView {
   public:
    explicit FileView(const VjFile* file) noexcept : file_(file) {}

    [[nodiscard]] explicit operator bool() const noexcept { return file_ != nullptr; }
    [[nodiscard]] const VjFile* get() const noexcept { return file_; }
    [[nodiscard]] std::string_view path() const noexcept {
        return file_ && file_->path ? std::string_view(file_->path) : std::string_view{};
    }
    [[nodiscard]] VjFileMode mode() const noexcept { return file_ ? file_->mode : 0; }
    [[nodiscard]] bool is_open() const noexcept { return file_ && file_->is_open; }
    [[nodiscard]] bool is_eof() const noexcept { return file_ && file_->is_eof; }
    [[nodiscard]] int error_code() const noexcept { return file_ ? file_->error_code : 0; }

   private:
    const VjFile* file_;
};

/** Move-only owner for a VjFile returned by vj_file_open. */
class FileGuard {
   public:
    explicit FileGuard(VjFile* file = nullptr) noexcept : file_(file) {}
    ~FileGuard() noexcept { reset(); }

    FileGuard(const FileGuard&) = delete;
    FileGuard& operator=(const FileGuard&) = delete;
    FileGuard(FileGuard&& other) noexcept : file_(other.release()) {}
    FileGuard& operator=(FileGuard&& other) noexcept {
        if (this != &other) {
            reset();
            file_ = other.release();
        }
        return *this;
    }

    [[nodiscard]] explicit operator bool() const noexcept { return file_ != nullptr; }
    [[nodiscard]] VjFile* get() const noexcept { return file_; }
    [[nodiscard]] FileView view() const noexcept { return FileView(file_); }
    [[nodiscard]] VjFile* release() noexcept { return std::exchange(file_, nullptr); }

    void reset(VjFile* file = nullptr) noexcept {
        if (file_ != nullptr) {
            vj_file_close(file_);
        }
        file_ = file;
    }

   private:
    VjFile* file_;
};

static_assert(!std::is_copy_constructible_v<FileGuard>);
static_assert(std::is_move_constructible_v<FileGuard>);
static_assert(std::is_trivially_copyable_v<FileView>);

}  // namespace vj

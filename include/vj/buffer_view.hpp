#pragma once

/**
 * @file buffer_view.hpp
 * @brief C++20 views and ownership contracts for string buffers.
 */

#include "vj/buffer.hpp"

#include <cstddef>
#include <string_view>
#include <type_traits>
#include <utility>

namespace vj {

class BufferView {
   public:
    explicit BufferView(const Buffer* buffer) noexcept : buffer_(buffer) {}

    [[nodiscard]] explicit operator bool() const noexcept { return buffer_ != nullptr; }
    [[nodiscard]] std::size_t length() const noexcept {
        return buffer_ ? buffer_->length : 0;
    }
    [[nodiscard]] std::size_t capacity() const noexcept {
        return buffer_ ? buffer_->capacity : 0;
    }
    [[nodiscard]] bool empty() const noexcept { return !buffer_ || buffer_is_empty(buffer_); }
    [[nodiscard]] const char* c_str() const noexcept {
        return buffer_ ? buffer_cstr(buffer_) : "";
    }
    [[nodiscard]] std::string_view text() const noexcept {
        return std::string_view(c_str(), length());
    }
    [[nodiscard]] const Buffer* raw() const noexcept { return buffer_; }

   private:
    const Buffer* buffer_;
};

class BufferGuard {
   public:
    explicit BufferGuard(Buffer* buffer = nullptr) noexcept : buffer_(buffer) {}
    ~BufferGuard() noexcept { reset(); }

    BufferGuard(const BufferGuard&) = delete;
    BufferGuard& operator=(const BufferGuard&) = delete;
    BufferGuard(BufferGuard&& other) noexcept : buffer_(other.release()) {}
    BufferGuard& operator=(BufferGuard&& other) noexcept {
        if (this != &other) {
            reset();
            buffer_ = other.release();
        }
        return *this;
    }

    [[nodiscard]] explicit operator bool() const noexcept { return buffer_ != nullptr; }
    [[nodiscard]] Buffer* get() const noexcept { return buffer_; }
    [[nodiscard]] BufferView view() const noexcept { return BufferView(buffer_); }
    [[nodiscard]] Buffer* release() noexcept { return std::exchange(buffer_, nullptr); }
    void reset(Buffer* buffer = nullptr) noexcept {
        if (buffer_) buffer_destroy(buffer_);
        buffer_ = buffer;
    }

    /** Consume the buffer through the documented transfer-to-string operation. */
    [[nodiscard]] char* consume_to_string() noexcept {
        return buffer_ ? buffer_to_string(release()) : nullptr;
    }

   private:
    Buffer* buffer_;
};

static_assert(!std::is_copy_constructible_v<BufferGuard>);
static_assert(std::is_trivially_copyable_v<BufferView>);

}  // namespace vj

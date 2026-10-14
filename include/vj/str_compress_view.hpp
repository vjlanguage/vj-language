#pragma once

/**
 * @file str_compress_view.hpp
 * @brief C++20 views and ownership contracts for string compression.
 */

#include "vj/str_compress.hpp"

#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <utility>

namespace vj {

enum class StrCompressMethod : int {
    none = VJ_STR_COMPRESS_NONE,
    rle = VJ_STR_COMPRESS_RLE,
    dictionary = VJ_STR_COMPRESS_DICT,
    rope = VJ_STR_COMPRESS_ROPE,
};

enum class RopeNodeKind : int {
    leaf = VJ_ROPE_LEAF,
    concat = VJ_ROPE_CONCAT,
};

template <typename T, void (*Destroy)(T*)>
class StringHandleGuard {
   public:
    explicit StringHandleGuard(T* handle = nullptr) noexcept : handle_(handle) {}
    ~StringHandleGuard() noexcept { reset(); }

    StringHandleGuard(const StringHandleGuard&) = delete;
    StringHandleGuard& operator=(const StringHandleGuard&) = delete;
    StringHandleGuard(StringHandleGuard&& other) noexcept : handle_(other.release()) {}

    StringHandleGuard& operator=(StringHandleGuard&& other) noexcept {
        if (this != &other) {
            reset();
            handle_ = other.release();
        }
        return *this;
    }

    [[nodiscard]] explicit operator bool() const noexcept { return handle_ != nullptr; }
    [[nodiscard]] T* get() const noexcept { return handle_; }
    [[nodiscard]] T* release() noexcept { return std::exchange(handle_, nullptr); }

    void reset(T* handle = nullptr) noexcept {
        if (handle_ != nullptr) {
            Destroy(handle_);
        }
        handle_ = handle;
    }

   private:
    T* handle_;
};

class RleStringView {
   public:
    explicit RleStringView(const VjRLEString* rle) noexcept : rle_(rle) {}
    [[nodiscard]] explicit operator bool() const noexcept { return rle_ != nullptr; }
    [[nodiscard]] const VjRLEString* get() const noexcept { return rle_; }
    [[nodiscard]] std::size_t size() const noexcept { return rle_ ? rle_->size : 0; }
    [[nodiscard]] std::size_t decoded_length() const noexcept {
        return rle_ ? rle_->decoded_len : 0;
    }
    [[nodiscard]] float ratio() const noexcept { return rle_ ? vj_rle_ratio(rle_) : 0.0F; }

   private:
    const VjRLEString* rle_;
};

class RopeStringView {
   public:
    explicit RopeStringView(const VjRope* rope) noexcept : rope_(rope) {}
    [[nodiscard]] explicit operator bool() const noexcept { return rope_ != nullptr; }
    [[nodiscard]] const VjRope* get() const noexcept { return rope_; }
    [[nodiscard]] std::size_t length() const noexcept { return vj_rope_length(rope_); }
    [[nodiscard]] std::size_t node_count() const noexcept { return rope_ ? rope_->node_count : 0; }
    [[nodiscard]] std::size_t depth() const noexcept { return rope_ ? rope_->depth : 0; }

   private:
    const VjRope* rope_;
};

struct DedupStats {
    std::size_t total_strings;
    std::size_t unique_strings;
    std::size_t bytes_saved;
};

class StringDedupView {
   public:
    explicit StringDedupView(const VjStringDedup* dedup) noexcept : dedup_(dedup) {}
    [[nodiscard]] explicit operator bool() const noexcept { return dedup_ != nullptr; }
    [[nodiscard]] const VjStringDedup* get() const noexcept { return dedup_; }
    [[nodiscard]] bool contains(const char* string, std::size_t length) const noexcept {
        return dedup_ && vj_dedup_contains(dedup_, string, length);
    }
    [[nodiscard]] DedupStats stats() const noexcept {
        DedupStats result{};
        if (dedup_) {
            vj_dedup_stats(dedup_, &result.total_strings, &result.unique_strings,
                           &result.bytes_saved);
        }
        return result;
    }

   private:
    const VjStringDedup* dedup_;
};

class CompressedStringView {
   public:
    explicit CompressedStringView(const VjCompressedString* string) noexcept : string_(string) {}
    [[nodiscard]] explicit operator bool() const noexcept { return string_ != nullptr; }
    [[nodiscard]] const VjCompressedString* get() const noexcept { return string_; }
    [[nodiscard]] StrCompressMethod method() const noexcept {
        return string_ ? static_cast<StrCompressMethod>(string_->method)
                       : StrCompressMethod::none;
    }
    [[nodiscard]] std::size_t length() const noexcept { return string_ ? vj_cstr_length(string_) : 0; }
    [[nodiscard]] uint32_t hash() const noexcept { return string_ ? vj_cstr_hash(string_) : 0; }

   private:
    const VjCompressedString* string_;
};

using RleStringGuard = StringHandleGuard<VjRLEString, &vj_rle_destroy>;
using RopeStringGuard = StringHandleGuard<VjRope, &vj_rope_destroy>;
using StringDedupGuard = StringHandleGuard<VjStringDedup, &vj_dedup_destroy>;
using CompressedStringGuard = StringHandleGuard<VjCompressedString, &vj_cstr_destroy>;

static_assert(!std::is_copy_constructible_v<RleStringGuard>);
static_assert(std::is_move_constructible_v<RleStringGuard>);
static_assert(!std::is_copy_constructible_v<RopeStringGuard>);
static_assert(!std::is_copy_constructible_v<StringDedupGuard>);
static_assert(!std::is_copy_constructible_v<CompressedStringGuard>);
static_assert(std::is_trivially_copyable_v<RleStringView>);
static_assert(std::is_trivially_copyable_v<RopeStringView>);
static_assert(std::is_trivially_copyable_v<StringDedupView>);
static_assert(std::is_trivially_copyable_v<CompressedStringView>);

}  // namespace vj

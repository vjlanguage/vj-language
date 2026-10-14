#pragma once

/**
 * @file regex_view.hpp
 * @brief C++20 views and ownership contracts for the regex ABI.
 */

#include "vj/regex.hpp"

#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <utility>

namespace vj {

enum class RegexFlag : uint32_t {
    none = VJ_REGEX_NONE,
    ignore_case = VJ_REGEX_IGNORE_CASE,
    multiline = VJ_REGEX_MULTILINE,
    dotall = VJ_REGEX_DOTALL,
    global = VJ_REGEX_GLOBAL,
};

[[nodiscard]] constexpr uint32_t operator|(RegexFlag left, RegexFlag right) noexcept {
    return static_cast<uint32_t>(left) | static_cast<uint32_t>(right);
}

template <typename T, void (*Destroy)(T*)>
class RegexHandleGuard {
   public:
    explicit RegexHandleGuard(T* handle = nullptr) noexcept : handle_(handle) {}
    ~RegexHandleGuard() noexcept { reset(); }

    RegexHandleGuard(const RegexHandleGuard&) = delete;
    RegexHandleGuard& operator=(const RegexHandleGuard&) = delete;
    RegexHandleGuard(RegexHandleGuard&& other) noexcept : handle_(other.release()) {}

    RegexHandleGuard& operator=(RegexHandleGuard&& other) noexcept {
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

class RegexView {
   public:
    explicit RegexView(const VjRegex* regex) noexcept : regex_(regex) {}
    [[nodiscard]] explicit operator bool() const noexcept { return regex_ != nullptr; }
    [[nodiscard]] const VjRegex* get() const noexcept { return regex_; }
    [[nodiscard]] const char* pattern() const noexcept { return regex_ ? regex_->pattern : nullptr; }
    [[nodiscard]] std::size_t pattern_length() const noexcept {
        return regex_ ? regex_->pattern_len : 0;
    }
    [[nodiscard]] uint32_t flags() const noexcept { return regex_ ? regex_->flags : 0; }
    [[nodiscard]] const char* error() const noexcept { return regex_ ? vj_regex_error(regex_) : nullptr; }

   private:
    const VjRegex* regex_;
};

class MatchView {
   public:
    explicit MatchView(const VjMatch* match) noexcept : match_(match) {}
    [[nodiscard]] explicit operator bool() const noexcept { return match_ != nullptr; }
    [[nodiscard]] const VjMatch* get() const noexcept { return match_; }
    [[nodiscard]] const char* start() const noexcept { return match_ ? match_->start : nullptr; }
    [[nodiscard]] std::size_t length() const noexcept { return match_ ? match_->length : 0; }
    [[nodiscard]] std::size_t group_count() const noexcept {
        return match_ ? match_->group_count : 0;
    }

   private:
    const VjMatch* match_;
};

using RegexGuard = RegexHandleGuard<VjRegex, &vj_regex_free>;

static_assert(!std::is_copy_constructible_v<RegexGuard>);
static_assert(std::is_move_constructible_v<RegexGuard>);
static_assert(std::is_trivially_copyable_v<RegexView>);
static_assert(std::is_trivially_copyable_v<MatchView>);

}  // namespace vj

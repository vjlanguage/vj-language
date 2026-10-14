#pragma once

/**
 * @file secure_random_view.hpp
 * @brief C++20 views and ownership contracts for secure random contexts.
 */

#include "vj/secure_random.hpp"

#include <type_traits>
#include <utility>

namespace vj {

enum class RandomError : int {
    ok = VJ_RANDOM_OK,
    init_failed = VJ_RANDOM_ERROR_INIT_FAILED,
    entropy_exhausted = VJ_RANDOM_ERROR_ENTROPY_EXHAUSTED,
    invalid_range = VJ_RANDOM_ERROR_INVALID_RANGE,
    buffer_too_small = VJ_RANDOM_ERROR_BUFFER_TOO_SMALL,
    not_available = VJ_RANDOM_ERROR_NOT_AVAILABLE,
};

[[nodiscard]] constexpr RandomError to_random_error(VjRandomError error) noexcept {
    return static_cast<RandomError>(error);
}

class RandomResult {
   public:
    explicit constexpr RandomResult(VjRandomError error) noexcept
        : error_(to_random_error(error)) {}
    explicit constexpr RandomResult(RandomError error) noexcept : error_(error) {}

    [[nodiscard]] constexpr RandomError error() const noexcept { return error_; }
    [[nodiscard]] constexpr bool is_ok() const noexcept {
        return error_ == RandomError::ok;
    }
    [[nodiscard]] constexpr bool is_error() const noexcept { return !is_ok(); }
    [[nodiscard]] constexpr VjRandomError raw() const noexcept {
        return static_cast<VjRandomError>(error_);
    }

   private:
    RandomError error_;
};

class SecureRandomView {
   public:
    explicit SecureRandomView(const VjSecureRandom* random) noexcept : random_(random) {}

    [[nodiscard]] explicit operator bool() const noexcept { return random_ != nullptr; }
    [[nodiscard]] const VjSecureRandom* get() const noexcept { return random_; }

   private:
    const VjSecureRandom* random_;
};

class SecureRandomGuard {
   public:
    SecureRandomGuard() noexcept : random_(vj_secure_random_create()) {}
    ~SecureRandomGuard() noexcept { reset(); }

    SecureRandomGuard(const SecureRandomGuard&) = delete;
    SecureRandomGuard& operator=(const SecureRandomGuard&) = delete;

    SecureRandomGuard(SecureRandomGuard&& other) noexcept : random_(other.release()) {}

    SecureRandomGuard& operator=(SecureRandomGuard&& other) noexcept {
        if (this != &other) {
            reset();
            random_ = other.release();
        }
        return *this;
    }

    [[nodiscard]] explicit operator bool() const noexcept { return random_ != nullptr; }
    [[nodiscard]] VjSecureRandom* get() const noexcept { return random_; }
    [[nodiscard]] SecureRandomView view() const noexcept { return SecureRandomView(random_); }
    [[nodiscard]] VjSecureRandom* release() noexcept { return std::exchange(random_, nullptr); }

    void reset(VjSecureRandom* random = nullptr) noexcept {
        if (random_ != nullptr) {
            vj_secure_random_destroy(random_);
        }
        random_ = random;
    }

   private:
    VjSecureRandom* random_;
};

static_assert(!std::is_copy_constructible_v<SecureRandomGuard>);
static_assert(std::is_move_constructible_v<SecureRandomGuard>);
static_assert(std::is_trivially_copyable_v<SecureRandomView>);
static_assert(std::is_trivially_copyable_v<RandomResult>);

}  // namespace vj

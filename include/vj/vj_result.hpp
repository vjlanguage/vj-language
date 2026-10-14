#pragma once
/**
 * @file vj_result.hpp
 * @brief Phase 3 — lightweight Result<T, E> type for VJ Language C++ code
 *
 * Provides a value-based error-handling type so C++ components can return
 * either a value or an error without exceptions.
 *
 * When compiling with Clang ≥ 16 in C++23 mode where __cpp_lib_expected ≥
 * 202202L, this header uses std::expected directly.  Otherwise it falls
 * back to a self-contained implementation compatible with C++17/C++20.
 *
 * Usage:
 *   vj::Result<int, std::string> div(int a, int b) {
 *       if (b == 0) return vj::Err("division by zero");
 *       return vj::Ok(a / b);
 *   }
 *   auto r = div(10, 2);
 *   if (r) { use(*r); }
 *   else   { log(r.error()); }
 */

// -------------------------------------------------------------------
// std::expected path (C++23 or later with conforming library)
// -------------------------------------------------------------------
#if defined(__cpp_lib_expected) && __cpp_lib_expected >= 202202L
#include <expected>

namespace vj {

template <typename T, typename E>
using Result = std::expected<T, E>;

template <typename T>
inline auto Ok(T&& value) {
    return std::expected<std::decay_t<T>, void>(std::forward<T>(value));
}

template <typename E>
inline auto Err(E&& err) {
    return std::unexpected<std::decay_t<E>>(std::forward<E>(err));
}

}  // namespace vj

#else
// -------------------------------------------------------------------
// Fallback — C++17/C++20 compatible implementation
// -------------------------------------------------------------------
#include <cassert>
#include <cstdint>
#include <type_traits>
#include <utility>
#include <variant>

namespace vj {

// Tag types for construction disambiguation
template <typename T>
struct OkTag {
    T value;
    template <typename U>
    explicit OkTag(U&& v) : value(std::forward<U>(v)) {}
};

template <typename E>
struct ErrTag {
    E error;
    template <typename U>
    explicit ErrTag(U&& e) : error(std::forward<U>(e)) {}
};

template <typename T, typename E>
class Result {
    static_assert(!std::is_same_v<T, void>, "Use Result<std::monostate, E> for void success");
    static_assert(!std::is_same_v<E, void>, "Use Result<T, std::monostate> for void error");

    std::variant<T, E> storage_;
    enum Tag : uint8_t { OK_TAG = 0, ERR_TAG = 1 } tag_;

   public:
    // Construct from OkTag
    template <typename U>
    /*implicit*/ Result(OkTag<U> ok)
        : storage_(std::in_place_index<0>, std::move(ok.value)), tag_(OK_TAG) {}

    // Construct from ErrTag
    template <typename F>
    /*implicit*/ Result(ErrTag<F> err)
        : storage_(std::in_place_index<1>, std::move(err.error)), tag_(ERR_TAG) {}

    // Copy / move
    Result(const Result&) = default;
    Result(Result&&) = default;
    Result& operator=(const Result&) = default;
    Result& operator=(Result&&) = default;

    // Observers
    [[nodiscard]] bool ok() const noexcept {
        return tag_ == OK_TAG;
    }
    explicit operator bool() const noexcept {
        return ok();
    }

    [[nodiscard]] T& value() & {
        assert(ok());
        return std::get<0>(storage_);
    }
    [[nodiscard]] const T& value() const& {
        assert(ok());
        return std::get<0>(storage_);
    }
    [[nodiscard]] T value() && {
        assert(ok());
        return std::get<0>(std::move(storage_));
    }

    [[nodiscard]] T& operator*() & {
        return value();
    }
    [[nodiscard]] const T& operator*() const& {
        return value();
    }

    [[nodiscard]] T* operator->() {
        return &value();
    }
    [[nodiscard]] const T* operator->() const {
        return &value();
    }

    [[nodiscard]] E& error() & {
        assert(!ok());
        return std::get<1>(storage_);
    }
    [[nodiscard]] const E& error() const& {
        assert(!ok());
        return std::get<1>(storage_);
    }

    // Value-or
    template <typename U>
    [[nodiscard]] T value_or(U&& default_value) const& {
        return ok() ? value() : static_cast<T>(std::forward<U>(default_value));
    }
    template <typename U>
    [[nodiscard]] T value_or(U&& default_value) && {
        return ok() ? std::move(value()) : static_cast<T>(std::forward<U>(default_value));
    }
};

// Factory helpers
template <typename T>
[[nodiscard]] inline OkTag<std::decay_t<T>> Ok(T&& v) {
    return OkTag<std::decay_t<T>>(std::forward<T>(v));
}

template <typename E>
[[nodiscard]] inline ErrTag<std::decay_t<E>> Err(E&& e) {
    return ErrTag<std::decay_t<E>>(std::forward<E>(e));
}

}  // namespace vj
#endif  // std::expected fallback

#pragma once

/**
 * @file linter_view.hpp
 * @brief C++20 ownership wrapper for the VJ linter.
 */

#include "vj/linter.hpp"

#include <type_traits>

namespace vj {

/** Move-only owner for a linter returned by vj_linter_create*. */
class LinterGuard final {
   public:
    explicit LinterGuard(::VjLinter* linter = nullptr) noexcept : linter_(linter) {}
    ~LinterGuard() noexcept { reset(); }

    LinterGuard(const LinterGuard&) = delete;
    LinterGuard& operator=(const LinterGuard&) = delete;
    LinterGuard(LinterGuard&& other) noexcept : linter_(other.release()) {}
    LinterGuard& operator=(LinterGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] ::VjLinter* raw() const noexcept { return linter_; }
    [[nodiscard]] ::VjLinter* release() noexcept {
        ::VjLinter* result = linter_;
        linter_ = nullptr;
        return result;
    }

    void reset(::VjLinter* linter = nullptr) noexcept {
        if (linter_) vj_linter_destroy(linter_);
        linter_ = linter;
    }

   private:
    ::VjLinter* linter_ = nullptr;
};

static_assert(!std::is_copy_constructible_v<LinterGuard>);
static_assert(std::is_move_constructible_v<LinterGuard>);

}  // namespace vj

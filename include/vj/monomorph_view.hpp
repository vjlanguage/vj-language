#pragma once
/** @file monomorph_view.hpp @brief C++20 ownership wrapper for monomorph contexts. */

#include "vj/monomorph.hpp"

#include <type_traits>
#include <utility>

namespace vj {

/** Move-only owner for a monomorph context created by monomorph_context_create(). */
class MonomorphContextGuard final {
   public:
    explicit MonomorphContextGuard(MonomorphContext* context = nullptr) noexcept
        : context_(context) {}
    ~MonomorphContextGuard() noexcept { reset(); }

    MonomorphContextGuard(const MonomorphContextGuard&) = delete;
    MonomorphContextGuard& operator=(const MonomorphContextGuard&) = delete;
    MonomorphContextGuard(MonomorphContextGuard&& other) noexcept : context_(other.release()) {}
    MonomorphContextGuard& operator=(MonomorphContextGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] explicit operator bool() const noexcept { return context_ != nullptr; }
    [[nodiscard]] MonomorphContext* raw() const noexcept { return context_; }
    [[nodiscard]] MonomorphContext* release() noexcept { return std::exchange(context_, nullptr); }

    void reset(MonomorphContext* context = nullptr) noexcept {
        if (context_) monomorph_context_destroy(context_);
        context_ = context;
    }

   private:
    MonomorphContext* context_;
};

static_assert(!std::is_copy_constructible_v<MonomorphContextGuard>);
static_assert(std::is_move_constructible_v<MonomorphContextGuard>);

}  // namespace vj

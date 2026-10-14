#pragma once

/**
 * @file optimizer_state_view.hpp
 * @brief C++20 ownership wrappers for optimizer analysis state.
 */

#include "vj/const_prop.hpp"
#include "vj/copy_prop.hpp"
#include "vj/cse.hpp"

#include <type_traits>

namespace vj {

template <typename Handle, void (*Destroy)(Handle*)>
class OptimizerStateGuard final {
   public:
    explicit OptimizerStateGuard(Handle* handle = nullptr) noexcept : handle_(handle) {}
    ~OptimizerStateGuard() noexcept { reset(); }

    OptimizerStateGuard(const OptimizerStateGuard&) = delete;
    OptimizerStateGuard& operator=(const OptimizerStateGuard&) = delete;
    OptimizerStateGuard(OptimizerStateGuard&& other) noexcept : handle_(other.release()) {}
    OptimizerStateGuard& operator=(OptimizerStateGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] Handle* raw() const noexcept { return handle_; }
    [[nodiscard]] Handle* release() noexcept {
        Handle* result = handle_;
        handle_ = nullptr;
        return result;
    }

    void reset(Handle* handle = nullptr) noexcept {
        if (handle_) Destroy(handle_);
        handle_ = handle;
    }

   private:
    Handle* handle_ = nullptr;
};

using ConstPropStateGuard =
    OptimizerStateGuard<::ConstPropState, &const_prop_state_destroy>;
using CopyTableGuard = OptimizerStateGuard<::CopyTable, &copy_table_destroy>;
using AvailableExpressionsGuard =
    OptimizerStateGuard<::AvailableExpressions, &avail_expr_destroy>;

static_assert(!std::is_copy_constructible_v<ConstPropStateGuard>);
static_assert(std::is_move_constructible_v<ConstPropStateGuard>);
static_assert(!std::is_copy_constructible_v<CopyTableGuard>);
static_assert(!std::is_copy_constructible_v<AvailableExpressionsGuard>);

}  // namespace vj

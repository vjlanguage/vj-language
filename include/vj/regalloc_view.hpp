#pragma once

/**
 * @file regalloc_view.hpp
 * @brief C++20 ownership wrappers for register-allocation handles.
 */

#include "vj/regalloc.hpp"

#include <type_traits>

namespace vj {

template <typename Handle, void (*Destroy)(Handle*)>
class RegallocHandleGuard final {
   public:
    explicit RegallocHandleGuard(Handle* handle = nullptr) noexcept : handle_(handle) {}
    ~RegallocHandleGuard() noexcept { reset(); }

    RegallocHandleGuard(const RegallocHandleGuard&) = delete;
    RegallocHandleGuard& operator=(const RegallocHandleGuard&) = delete;
    RegallocHandleGuard(RegallocHandleGuard&& other) noexcept : handle_(other.release()) {}
    RegallocHandleGuard& operator=(RegallocHandleGuard&& other) noexcept {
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

using RegAllocGuard = RegallocHandleGuard<::RegAllocContext, &regalloc_destroy>;
using TargetMachineGuard = RegallocHandleGuard<::TargetMachine, &target_machine_destroy>;

static_assert(!std::is_copy_constructible_v<RegAllocGuard>);
static_assert(std::is_move_constructible_v<RegAllocGuard>);
static_assert(!std::is_copy_constructible_v<TargetMachineGuard>);
static_assert(std::is_move_constructible_v<TargetMachineGuard>);

}  // namespace vj

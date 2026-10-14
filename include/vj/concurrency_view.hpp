#pragma once

/**
 * @file concurrency_view.hpp
 * @brief C++20 ownership wrappers for concurrency runtime handles.
 */

#include "vj/concurrency.hpp"

#include <type_traits>

namespace vj {

template <typename Handle, void (*Destroy)(Handle*)>
class ConcurrencyHandleGuard final {
   public:
    explicit ConcurrencyHandleGuard(Handle* handle = nullptr) noexcept : handle_(handle) {}
    ~ConcurrencyHandleGuard() noexcept { reset(); }

    ConcurrencyHandleGuard(const ConcurrencyHandleGuard&) = delete;
    ConcurrencyHandleGuard& operator=(const ConcurrencyHandleGuard&) = delete;
    ConcurrencyHandleGuard(ConcurrencyHandleGuard&& other) noexcept : handle_(other.release()) {}
    ConcurrencyHandleGuard& operator=(ConcurrencyHandleGuard&& other) noexcept {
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

using SchedulerGuard =
    ConcurrencyHandleGuard<::VjScheduler, &vj_scheduler_destroy>;
using ChannelGuard = ConcurrencyHandleGuard<::VjChannel, &vj_channel_destroy>;
using MutexGuard = ConcurrencyHandleGuard<::VjMutex, &vj_mutex_destroy>;
using SemaphoreGuard =
    ConcurrencyHandleGuard<::VjSemaphore, &vj_semaphore_destroy>;
using BarrierGuard = ConcurrencyHandleGuard<::VjBarrier, &vj_barrier_destroy>;
using CondVarGuard = ConcurrencyHandleGuard<::VjCondVar, &vj_condvar_destroy>;
using WaitGroupGuard =
    ConcurrencyHandleGuard<::VjWaitGroup, &vj_waitgroup_destroy>;

static_assert(!std::is_copy_constructible_v<SchedulerGuard>);
static_assert(std::is_move_constructible_v<SchedulerGuard>);
static_assert(!std::is_copy_constructible_v<ChannelGuard>);
static_assert(!std::is_copy_constructible_v<MutexGuard>);
static_assert(!std::is_copy_constructible_v<SemaphoreGuard>);
static_assert(!std::is_copy_constructible_v<BarrierGuard>);
static_assert(!std::is_copy_constructible_v<CondVarGuard>);
static_assert(!std::is_copy_constructible_v<WaitGroupGuard>);

}  // namespace vj

/**
 * @file async_view.hpp
 * @brief Phase 8/B3 C++20 wrappers for async runtime handles.
 *
 * Implements the ownership contracts in `runtime/ownership.hpp`:
 *  - FutureGuard    — shared retain/release (`HandleTransfer::SharedRetain`)
 *  - ExecutorGuard  — sole owner (`HandleTransfer::MoveOnly`)
 *  - PromiseGuard   — sole owner until settled/destroyed (`HandleTransfer::MoveOnly`)
 */

#pragma once
#ifndef VJ_ASYNC_VIEW_HPP
#define VJ_ASYNC_VIEW_HPP

#include "vj/async.hpp"
#include "vj/runtime/ownership.hpp"

#include <cstdint>
#include <type_traits>
#include <utility>

namespace vj {

enum class FutureState : int {
    Pending = VJ_FUTURE_PENDING,
    Running = VJ_FUTURE_RUNNING,
    Resolved = VJ_FUTURE_RESOLVED,
    Rejected = VJ_FUTURE_REJECTED,
    Cancelled = VJ_FUTURE_CANCELLED,
};

enum class FutureWaitResult : int {
    Resolved = VJ_FUTURE_WAIT_RESOLVED,
    Rejected = VJ_FUTURE_WAIT_REJECTED,
    Cancelled = VJ_FUTURE_WAIT_CANCELLED,
    TimedOut = VJ_FUTURE_WAIT_TIMED_OUT,
    Invalid = VJ_FUTURE_WAIT_INVALID,
};

enum class AsyncTaskState : int {
    Created = VJ_ASYNC_TASK_CREATED,
    Queued = VJ_ASYNC_TASK_QUEUED,
    Running = VJ_ASYNC_TASK_RUNNING,
    Suspended = VJ_ASYNC_TASK_SUSPENDED,
    Completed = VJ_ASYNC_TASK_COMPLETED,
    Failed = VJ_ASYNC_TASK_FAILED,
};

enum class ExecutorType : int {
    SingleThreaded = VJ_EXECUTOR_SINGLE_THREADED,
    ThreadPool = VJ_EXECUTOR_THREAD_POOL,
    WorkStealing = VJ_EXECUTOR_WORK_STEALING,
};

/**
 * @brief Borrowed result of reading a future.
 *
 * `error` is owned by the future according to its configured async ownership
 * hooks. This value never releases or retains that payload; keep the source
 * `FutureGuard` alive while consuming the view.
 */
struct FutureResultView final {
    bool resolved = false;
    uint64_t value = 0;
    void* error = nullptr;
};

/** Borrowed result of a bounded future wait. */
struct FutureWaitView final {
    FutureWaitResult status = FutureWaitResult::Invalid;
    uint64_t value = 0;
    void* error = nullptr;

    [[nodiscard]] bool completed() const noexcept {
        return status == FutureWaitResult::Resolved ||
               status == FutureWaitResult::Rejected ||
               status == FutureWaitResult::Cancelled;
    }
};

static_assert(std::is_trivially_copyable_v<FutureResultView>);
static_assert(std::is_trivially_copyable_v<FutureWaitView>);

class FutureGuard {
   public:
    explicit FutureGuard(VjFuture* future = nullptr) noexcept : future_(future) {}

    ~FutureGuard() noexcept {
        reset();
    }

    FutureGuard(const FutureGuard& other) noexcept : future_(other.future_) {
        retain_if_nonnull();
    }

    FutureGuard& operator=(const FutureGuard& other) noexcept {
        if (this != &other) {
            reset();
            future_ = other.future_;
            retain_if_nonnull();
        }
        return *this;
    }

    FutureGuard(FutureGuard&& other) noexcept : future_(other.future_) {
        other.future_ = nullptr;
    }

    FutureGuard& operator=(FutureGuard&& other) noexcept {
        if (this != &other) {
            reset();
            future_ = other.future_;
            other.future_ = nullptr;
        }
        return *this;
    }

    static_assert(runtime::ownership::AsyncOwnership::future_handle ==
                  runtime::ownership::HandleTransfer::SharedRetain);

    explicit operator bool() const noexcept {
        return future_ != nullptr;
    }

    VjFuture* raw() const noexcept {
        return future_;
    }

    VjFutureState state() const noexcept {
        return future_ ? vj_future_state(future_) : VJ_FUTURE_PENDING;
    }

    [[nodiscard]] FutureState typed_state() const noexcept {
        return static_cast<FutureState>(state());
    }

    [[nodiscard]] FutureResultView get_result() const noexcept {
        FutureResultView result{};
        if (future_) {
            result.resolved = vj_future_get(future_, &result.value, &result.error);
        }
        return result;
    }

    [[nodiscard]] FutureWaitView wait_for(uint64_t timeout_ms) const noexcept {
        FutureWaitView result{};
        if (future_) {
            result.status = static_cast<FutureWaitResult>(
                vj_future_wait_for(future_, timeout_ms, &result.value, &result.error));
        }
        return result;
    }

    [[nodiscard]] VjFuture* release() noexcept {
        VjFuture* tmp = future_;
        future_ = nullptr;
        return tmp;
    }

    void reset(VjFuture* future = nullptr) noexcept {
        if (future_) {
            vj_future_release(future_);
        }
        future_ = future;
    }

   private:
    void retain_if_nonnull() noexcept {
        if (future_) {
            vj_future_retain(future_);
        }
    }

    VjFuture* future_ = nullptr;
};

class PromiseGuard {
   public:
    explicit PromiseGuard(VjPromise* promise = nullptr) noexcept : promise_(promise) {}

    ~PromiseGuard() noexcept {
        reset();
    }

    PromiseGuard(const PromiseGuard&) = delete;
    PromiseGuard& operator=(const PromiseGuard&) = delete;

    PromiseGuard(PromiseGuard&& other) noexcept : promise_(other.promise_) {
        other.promise_ = nullptr;
    }

    PromiseGuard& operator=(PromiseGuard&& other) noexcept {
        if (this != &other) {
            reset();
            promise_ = other.promise_;
            other.promise_ = nullptr;
        }
        return *this;
    }

    static_assert(runtime::ownership::AsyncOwnership::promise_handle ==
                  runtime::ownership::HandleTransfer::MoveOnly);

    explicit operator bool() const noexcept {
        return promise_ != nullptr;
    }

    VjPromise* raw() const noexcept {
        return promise_;
    }

    VjFuture* future() const noexcept {
        return promise_ ? vj_promise_get_future(promise_) : nullptr;
    }

    [[nodiscard]] VjPromise* release() noexcept {
        VjPromise* tmp = promise_;
        promise_ = nullptr;
        return tmp;
    }

    void reset(VjPromise* promise = nullptr) noexcept {
        if (promise_) {
            vj_promise_destroy(promise_);
        }
        promise_ = promise;
    }

   private:
    VjPromise* promise_ = nullptr;
};

class ExecutorGuard {
   public:
    explicit ExecutorGuard(VjAsyncExecutor* executor = nullptr) noexcept : executor_(executor) {}

    ~ExecutorGuard() noexcept {
        reset();
    }

    ExecutorGuard(const ExecutorGuard&) = delete;
    ExecutorGuard& operator=(const ExecutorGuard&) = delete;

    ExecutorGuard(ExecutorGuard&& other) noexcept : executor_(other.executor_) {
        other.executor_ = nullptr;
    }

    ExecutorGuard& operator=(ExecutorGuard&& other) noexcept {
        if (this != &other) {
            reset();
            executor_ = other.executor_;
            other.executor_ = nullptr;
        }
        return *this;
    }

    static_assert(runtime::ownership::AsyncOwnership::executor_handle ==
                  runtime::ownership::HandleTransfer::MoveOnly);

    explicit operator bool() const noexcept {
        return executor_ != nullptr;
    }

    VjAsyncExecutor* raw() const noexcept {
        return executor_;
    }

    [[nodiscard]] VjAsyncExecutor* release() noexcept {
        VjAsyncExecutor* tmp = executor_;
        executor_ = nullptr;
        return tmp;
    }

    void reset(VjAsyncExecutor* executor = nullptr) noexcept {
        if (executor_) {
            vj_executor_destroy(executor_);
        }
        executor_ = executor;
    }

   private:
    VjAsyncExecutor* executor_ = nullptr;
};

}  // namespace vj

#endif  // VJ_ASYNC_VIEW_HPP

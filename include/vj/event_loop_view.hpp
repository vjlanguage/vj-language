/**
 * @file event_loop_view.hpp
 * @brief B3 ownership contract for the thread-local event loop.
 *
 * The event loop has no transferable handle. Use the C APIs in
 * `include/vj/event_loop.hpp` on the owning thread only.
 */

#pragma once
#ifndef VJ_EVENT_LOOP_VIEW_HPP
#define VJ_EVENT_LOOP_VIEW_HPP

#include "vj/event_loop.hpp"
#include "vj/runtime/ownership.hpp"

#include <cstddef>
#include <functional>
#include <type_traits>
#include <utility>

namespace vj {

struct EventLoopPolicy {
    static_assert(runtime::ownership::EventLoopOwnership::loop_state ==
                  runtime::ownership::HandleTransfer::NonTransferable);
    static_assert(runtime::ownership::EventLoopOwnership::callbacks_run_on_current_thread);
};

/**
 * C++ callable adapter for a queued event-loop job.
 *
 * The adapter is borrowed by the queue: keep it alive until the queued job
 * has run or the queue has been reset. This makes the callback lifetime
 * explicit instead of exposing an untyped `void*` contract to C++ callers.
 */
class EventLoopCallback {
   public:
    using Function = std::function<void()>;

    EventLoopCallback() = default;
    explicit EventLoopCallback(Function function) : function_(std::move(function)) {}

    template <typename Callable>
        requires(!std::is_same_v<std::remove_cvref_t<Callable>, EventLoopCallback> &&
                 std::is_invocable_r_v<void, Callable&>)
    EventLoopCallback(Callable&& callable) : function_(std::forward<Callable>(callable)) {}

    [[nodiscard]] explicit operator bool() const noexcept {
        return static_cast<bool>(function_);
    }
    [[nodiscard]] VjMicrotaskFn* c_function() const noexcept { return &bridge; }
    [[nodiscard]] void* user_data() const noexcept {
        return const_cast<EventLoopCallback*>(this);
    }

   private:
    static void bridge(void* user_data) {
        auto* callback = static_cast<EventLoopCallback*>(user_data);
        if (callback->function_) callback->function_();
    }

    Function function_;
};

using NextTickCallback = EventLoopCallback;
using MicrotaskCallback = EventLoopCallback;

/** Queue a borrowed C++ callback on the corresponding Node-aligned queue. */
[[nodiscard]] inline bool enqueue_next_tick(const NextTickCallback& callback) noexcept {
    return callback ? vj_next_tick_enqueue(callback.c_function(), callback.user_data()) : false;
}

[[nodiscard]] inline bool enqueue_microtask(const MicrotaskCallback& callback) noexcept {
    return callback ? vj_microtask_enqueue(callback.c_function(), callback.user_data()) : false;
}

static_assert(std::is_move_constructible_v<EventLoopCallback>);

}  // namespace vj

#endif  // VJ_EVENT_LOOP_VIEW_HPP

#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <chrono>
#include <cstdint>

namespace vj::engine::cpp {
// One execution owns the native loop. Services and worker completion producers
// borrow it and must finish before destruction. All APIs except post are owner-
// thread operations. Each accepted native operation retains work until settlement.
class HostLoop final {
public:
    enum class DrainOrigin : unsigned char { NonWake, WakeHandler, PostHandler };
    struct DrainContext {
        DrainOrigin origin = DrainOrigin::NonWake;
        std::chrono::steady_clock::time_point handler_entered{};
        std::chrono::steady_clock::time_point native_wake_callback_entered{};
        int native_wake_blocker_type = -1;
        std::chrono::steady_clock::time_point native_wake_signal_started{};
        std::chrono::steady_clock::time_point native_wake_signal_returned{};
        bool completion_scan_preceded = false;
        std::uint64_t native_wake_generation = 0;
    };
    HostLoop();
    ~HostLoop();
    HostLoop(const HostLoop&) = delete;
    HostLoop& operator=(const HostLoop&) = delete;
    void check_owner() const;
    void run();
    void retain_work();
    void release_work();
    // Callback storage may allocate. Callers handle submission failure and must
    // join producers before loop destruction; callbacks run on the owner thread.
    // A callback owns its work retirement and must release it on every path
    // (including failure). Callback exceptions are retained while other accepted
    // callbacks continue, then rethrown after run finishes; they are never lost.
    void post(std::function<void()> callback);
    // Persistent completion sources drain authoritative native result storage.
    // Registration/removal occur outside run; worker wake performs no allocation.
    void watch(void* key, std::function<void()> drain);
    void watch_with_context(void* key, std::function<void(const DrainContext&)> drain);
    void unwatch(void* key);
    // One replaceable, one-shot wakeup belongs to a registered source. The
    // source checks its own deadlines when drained. A timer retains the native
    // loop until expiry or cancellation; accepted operations independently retain
    // work until settlement. Unwatch cancels the timer. These APIs are owner-
    // thread only and never invoke callbacks inline.
    void arm_wakeup(void* key, std::chrono::milliseconds delay);
    void cancel_wakeup(void* key);
    bool wakeup_armed(void* key) const;
    bool has_pending_wake() const noexcept;
    const std::atomic<bool>* native_yield_signal() const noexcept;
    bool has_deferred_callbacks_for_current_wake() const noexcept;
    void request_post_handler_drain(void* key, bool completion_scan_preceded = false) noexcept;
    void wake() noexcept;
    void attach_service();
    void detach_service() noexcept;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}

#pragma once
#include <functional>
#include <memory>
#include <chrono>

namespace vj::engine::cpp {
// One execution owns the native loop. Services and worker completion producers
// borrow it and must finish before destruction. All APIs except post are owner-
// thread operations. Each accepted native operation retains work until settlement.
class HostLoop final {
public:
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
    void unwatch(void* key);
    // One replaceable, one-shot wakeup belongs to a registered source. The
    // source checks its own deadlines when drained. A timer retains the native
    // loop until expiry or cancellation; accepted operations independently retain
    // work until settlement. Unwatch cancels the timer. These APIs are owner-
    // thread only and never invoke callbacks inline.
    void arm_wakeup(void* key, std::chrono::milliseconds delay);
    void cancel_wakeup(void* key);
    bool wakeup_armed(void* key) const;
    void wake() noexcept;
    void attach_service();
    void detach_service() noexcept;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}

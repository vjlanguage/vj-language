#pragma once
#include "vj/native_completion_inbox.hpp"
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <optional>

namespace vj::engine::cpp {
// Queues own completions; this gate only requests another producer drain.
class NativeHostWake final : public NativeCompletionWake {
    std::mutex mutex_;
    std::condition_variable changed_;
    std::shared_ptr<NativeCompletionWake> target_;
    bool signaled_=false,closed_=false;
public:
    using Clock=std::chrono::steady_clock;
    void notify() noexcept override {
        std::lock_guard lock(mutex_);if(closed_)return;
        signaled_=true;changed_.notify_one();if(target_)target_->notify();
    }
    // Target notification must not reenter this gate.
    void set_target(std::shared_ptr<NativeCompletionWake> target) noexcept {
        std::lock_guard lock(mutex_);target_=std::move(target);
        if(!closed_ && signaled_ && target_)target_->notify();
    }
    void begin_drain() noexcept {std::lock_guard lock(mutex_);signaled_=false;}
    void wait(std::optional<Clock::time_point> deadline) {
        std::unique_lock lock(mutex_);const auto ready=[&]{return signaled_ || closed_;};
        if(deadline)changed_.wait_until(lock,*deadline,ready);else changed_.wait(lock,ready);
    }
    void close() noexcept {
        std::lock_guard lock(mutex_);closed_=true;target_.reset();changed_.notify_all();
    }
};
}

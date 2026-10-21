#pragma once

#include "vj/component_job_runtime.hpp"
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>

namespace vj::engine::cpp {

// RCU-style owner for product runtime generations. A request acquires one
// immutable runtime lease; publishing a replacement is atomic for new
// requests, while the old generation drains until its leases are released.
// Runtime state, heaps, schedulers, and tier owners therefore share one
// lifetime boundary instead of being patched independently.
class ComponentRuntimeGenerationOwner final {
    struct State {
        std::uint64_t epoch;
        std::shared_ptr<ComponentJobRuntime> runtime;
        std::size_t leases = 0;
        bool accepting = true;
        mutable std::mutex mutex;
        std::condition_variable drained;
        State(std::uint64_t value, std::shared_ptr<ComponentJobRuntime> owner)
            : epoch(value), runtime(std::move(owner)) {}
    };
    mutable std::mutex owner_mutex_;
    std::shared_ptr<State> current_;
    std::uint64_t next_epoch_ = 0;

    static void release(const std::shared_ptr<State>& state) noexcept {
        if (!state) return;
        std::lock_guard lock(state->mutex);
        if (state->leases) --state->leases;
        if (!state->accepting && state->leases == 0) state->drained.notify_all();
    }

public:
    class Lease final {
        friend class ComponentRuntimeGenerationOwner;
        std::shared_ptr<State> state_;
        explicit Lease(std::shared_ptr<State> state) : state_(std::move(state)) {}
    public:
        Lease() = default;
        Lease(const Lease&) = delete;
        Lease& operator=(const Lease&) = delete;
        Lease(Lease&& other) noexcept : state_(std::move(other.state_)) {}
        Lease& operator=(Lease&& other) noexcept {
            if (this == &other) return *this;
            reset();
            state_ = std::move(other.state_);
            return *this;
        }
        ~Lease() { reset(); }
        void reset() noexcept {
            auto state = std::move(state_);
            ComponentRuntimeGenerationOwner::release(state);
        }
        explicit operator bool() const noexcept { return static_cast<bool>(state_); }
        std::uint64_t epoch() const noexcept { return state_ ? state_->epoch : 0; }
        const std::shared_ptr<ComponentJobRuntime>& runtime() const noexcept {
            static const std::shared_ptr<ComponentJobRuntime> empty;
            return state_ ? state_->runtime : empty;
        }
    };

    struct Retired final {
        std::uint64_t epoch = 0;
        std::shared_ptr<State> state;
        explicit operator bool() const noexcept { return static_cast<bool>(state); }
    };

    bool publish(std::shared_ptr<ComponentJobRuntime> runtime, Retired& retired,
                 std::string& error) {
        error.clear();
        retired = {};
        if (!runtime) {
            error = "runtime generation publication requires a live runtime";
            return false;
        }
        std::lock_guard owner_lock(owner_mutex_);
        auto next = std::make_shared<State>(++next_epoch_, std::move(runtime));
        auto old = std::move(current_);
        if (old) {
            std::lock_guard old_lock(old->mutex);
            old->accepting = false;
            if (old->runtime && old->runtime->tiers()) old->runtime->tiers()->retire();
            retired = Retired{old->epoch, old};
        }
        current_ = std::move(next);
        return true;
    }

    Lease acquire(std::string& error) const {
        error.clear();
        // Select and register the lease under the publication lock so a
        // replacement cannot retire the selected state between these steps.
        std::lock_guard owner_lock(owner_mutex_);
        auto state = current_;
        if (!state) {
            error = "no runtime generation has been published";
            return {};
        }
        std::lock_guard state_lock(state->mutex);
        if (!state->accepting) {
            error = "runtime generation is draining";
            return {};
        }
        ++state->leases;
        return Lease(std::move(state));
    }

    bool wait_drained(const Retired& retired, std::chrono::milliseconds timeout,
                      std::string& error) const {
        error.clear();
        if (!retired.state) return true;
        std::unique_lock lock(retired.state->mutex);
        if (retired.state->leases == 0) return true;
        if (!retired.state->drained.wait_for(lock, timeout, [&] {
                return retired.state->leases == 0;
            })) {
            error = "runtime generation did not drain before its deadline";
            return false;
        }
        return true;
    }

    std::uint64_t current_epoch() const noexcept {
        std::lock_guard owner_lock(owner_mutex_);
        return current_ ? current_->epoch : 0;
    }
};

} // namespace vj::engine::cpp

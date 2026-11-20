#include "vj/host_loop.hpp"
#include "vj/runtime/diagnostic_config.hpp"
#include "Loop.h"
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <thread>
#include <mutex>
#include <vector>
#include <exception>

namespace vj::engine::cpp {
namespace { thread_local bool host_loop_live = false; }
struct HostLoop::Impl {
    std::thread::id owner = std::this_thread::get_id();
    uWS::Loop* loop = nullptr;
    us_timer_t* keepalive = nullptr;
    std::size_t pending = 0, services = 0;
    bool running = false;
    std::atomic<bool> wake_pending{false};
    std::atomic<bool> wake_signal_pending{false};
    std::atomic<bool> profile_wake_signal{false};
    std::atomic<std::uint64_t> wake_generation_counter{0};
    std::atomic<std::uint64_t> wake_signal_generation{0};
    std::atomic<std::int64_t> wake_signal_started_ns{0};
    std::atomic<std::int64_t> wake_signal_returned_ns{0};
    bool post_handler_pending = false;
    HostLoop::DrainContext pending_wake_context{};
    std::mutex mutex;
    std::vector<std::function<void()>> callbacks;
    std::exception_ptr failure;
    struct Source;
    struct Source {
        Impl* owner;
        void* key;
        std::function<void(const HostLoop::DrainContext&)> drain;
        us_timer_t* timer = nullptr;
        bool post_handler_requested = false;
        bool post_handler_completion_scan_preceded = false;
        Source(Impl* loop_owner, void* identity,
                std::function<void(const HostLoop::DrainContext&)> callback)
            : owner(loop_owner), key(identity), drain(std::move(callback)) {}
        ~Source() { if (timer) us_timer_close(timer); }
    };
    std::vector<std::shared_ptr<Source>> sources;
    static void drain_pending(Impl* owner, const HostLoop::DrainContext& context,
                              bool all_sources) noexcept {
        std::vector<std::function<void()>> callbacks;
        { std::lock_guard lock(owner->mutex); callbacks.swap(owner->callbacks); }
        for (auto& callback : callbacks) {
            try { callback(); }
            catch (...) { if (!owner->failure) owner->failure = std::current_exception(); }
        }
        const auto source_count = owner->sources.size();
        for (std::size_t index = 0; index < source_count; ++index) {
            auto source = owner->sources[index];
            if (!source) continue;
            if (!all_sources && !source->post_handler_requested) continue;
            auto source_context = context;
            source_context.completion_scan_preceded =
                !all_sources && source->post_handler_completion_scan_preceded;
            source->post_handler_requested = false;
            source->post_handler_completion_scan_preceded = false;
            try { source->drain(source_context); }
            catch (...) { if (!owner->failure) owner->failure = std::current_exception(); }
        }
        std::erase(owner->sources, nullptr);
        owner->post_handler_pending = std::any_of(owner->sources.begin(), owner->sources.end(),
            [](const auto& source) { return source && source->post_handler_requested; });
    }
};
HostLoop::HostLoop() {
    if (host_loop_live) throw std::logic_error("One program host loop is permitted per owner thread");
    auto state = std::make_unique<Impl>();
    state->loop = uWS::Loop::get();
    if (!state->loop) throw std::bad_alloc();
    state->loop->setWakeCallbackProfiling(
        vj::runtime::runtime_diagnostic_config().http_profile_set);
    state->profile_wake_signal.store(
        vj::runtime::runtime_diagnostic_config().http_profile_set, std::memory_order_relaxed);
    try {
        state->loop->addWakeHandler(state.get(), [owner = state.get()](auto* loop) {
            const bool profile_wake = owner->profile_wake_signal.load(std::memory_order_relaxed);
            const bool signal_pending = owner->wake_signal_pending.load(std::memory_order_acquire);
            const auto wake_signal_started_ns = profile_wake && signal_pending
                ? owner->wake_signal_started_ns.load(std::memory_order_acquire) : 0;
            const auto wake_signal_returned_ns = profile_wake && signal_pending
                ? owner->wake_signal_returned_ns.load(std::memory_order_acquire) : 0;
            const auto wake_generation = profile_wake && signal_pending
                ? owner->wake_signal_generation.load(std::memory_order_acquire) : 0;
            owner->wake_signal_pending.store(false, std::memory_order_release);
            if (owner->wake_pending.exchange(false, std::memory_order_acq_rel)) {
                owner->pending_wake_context = HostLoop::DrainContext{
                    HostLoop::DrainOrigin::WakeHandler,
                    vj::runtime::runtime_diagnostic_config().http_profile_set
                        ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{},
                    loop->wakeCallbackEntered(), loop->wakeBlockerType(),
                    std::chrono::steady_clock::time_point(std::chrono::nanoseconds(wake_signal_started_ns)),
                    std::chrono::steady_clock::time_point(std::chrono::nanoseconds(wake_signal_returned_ns)),
                    false, wake_generation};
                Impl::drain_pending(owner, owner->pending_wake_context, true);
                if (!owner->post_handler_pending) owner->pending_wake_context = {};
            }
        });
        state->loop->addPostHandler(state.get(), [owner = state.get()](auto*) {
            const bool wake_requested = owner->wake_pending.exchange(false, std::memory_order_acq_rel);
            if (!wake_requested && !owner->post_handler_pending) return;
            auto context = owner->pending_wake_context;
            owner->pending_wake_context = {};
            if (wake_requested) {
                context = {};
                if (owner->profile_wake_signal.load(std::memory_order_relaxed))
                    context.native_wake_generation =
                        owner->wake_signal_generation.load(std::memory_order_acquire);
            }
            context.origin = HostLoop::DrainOrigin::PostHandler;
            context.handler_entered = vj::runtime::runtime_diagnostic_config().http_profile_set
                ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
            Impl::drain_pending(owner, context, wake_requested);
        });
    } catch (...) {
        state->loop->removePostHandler(state.get());
        state->loop->removeWakeHandler(state.get());
        state->loop->setWakeCallbackProfiling(false);
        state->loop->free();
        throw;
    }
    impl_ = std::move(state);
    host_loop_live = true;
}
HostLoop::~HostLoop() {
    if (!impl_) return;
    if (impl_->owner != std::this_thread::get_id() || impl_->services ||
        impl_->pending || impl_->running || !impl_->sources.empty()) std::terminate();
    impl_->loop->removeWakeHandler(impl_.get());
    impl_->loop->removePostHandler(impl_.get());
    impl_->loop->setWakeCallbackProfiling(false);
    impl_->loop->free();
    host_loop_live = false;
}
void HostLoop::check_owner() const {
    if (impl_->owner != std::this_thread::get_id())
        throw std::logic_error("Program host loop accessed from another thread");
}
void HostLoop::run() {
    check_owner();
    if (impl_->running) throw std::logic_error("Program host loop cannot run recursively");
    struct Guard { bool& value; ~Guard() { value = false; } } guard{impl_->running};
    impl_->running = true;
    impl_->loop->run();
    if (impl_->failure) {
        auto failure = std::exchange(impl_->failure, {});
        std::rethrow_exception(failure);
    }
}
void HostLoop::retain_work() {
    check_owner();
    if (impl_->pending == std::numeric_limits<std::size_t>::max())
        throw std::overflow_error("Program host work count overflow");
    if (!impl_->pending) {
        // A referenced, unarmed timer keeps the loop alive without polling or
        // producing timer events. Completion wakeups are the actual events.
        impl_->keepalive = us_create_timer(reinterpret_cast<us_loop_t*>(impl_->loop), 0, 0);
        if (!impl_->keepalive) throw std::bad_alloc();
    }
    ++impl_->pending;
}
void HostLoop::release_work() {
    check_owner();
    if (!impl_->pending) throw std::logic_error("Program host work count underflow");
    if (!--impl_->pending) {
        us_timer_close(impl_->keepalive);
        impl_->keepalive = nullptr;
    }
}
void HostLoop::post(std::function<void()> callback) {
    if (!callback) throw std::invalid_argument("Program host completion callback is empty");
    {
        std::lock_guard lock(impl_->mutex);
        if (impl_->callbacks.size() == 65536)
            throw std::length_error("Program host completion queue is full");
        impl_->callbacks.push_back(std::move(callback));
    }
    wake();
}
void HostLoop::attach_service() {
    check_owner();
    if (impl_->services == std::numeric_limits<std::size_t>::max())
        throw std::overflow_error("Program host service count overflow");
    ++impl_->services;
}
void HostLoop::watch(void* key, std::function<void()> drain) {
    if(!drain)throw std::logic_error("Host completion source registration is invalid");
    watch_with_context(key,[callback=std::move(drain)](const DrainContext&){callback();});
}
void HostLoop::watch_with_context(void* key, std::function<void(const DrainContext&)> drain) {
    check_owner();
    if (!key || !drain)
        throw std::logic_error("Host completion source registration is invalid");
    for (const auto& source : impl_->sources)
        if (source && source->key == key) throw std::logic_error("Host completion source already registered");
    impl_->sources.push_back(std::make_shared<Impl::Source>(impl_.get(), key, std::move(drain)));
}
void HostLoop::unwatch(void* key) {
    check_owner();
    for (auto& source : impl_->sources) {
        if (source && source->key == key) {
            // Dispatch may still hold callback storage. Retire the native timer
            // immediately rather than waiting for that storage's last owner.
            if (source->timer) {
                us_timer_close(source->timer);
                source->timer = nullptr;
            }
            source.reset();
            if (!impl_->running) std::erase(impl_->sources, nullptr);
            return;
        }
    }
    throw std::logic_error("Host completion source is absent");
}
void HostLoop::arm_wakeup(void* key, std::chrono::milliseconds delay) {
    check_owner();
    if (delay.count() <= 0 || delay.count() > std::numeric_limits<int>::max())
        throw std::invalid_argument("Host wakeup delay is outside the native timer range");
    for (const auto& source : impl_->sources) {
        if (!source || source->key != key) continue;
        if (!source->timer) {
            // The selected kqueue/epoll backend decrements its active-poll count
            // when closing any timer, so this owner uses a counted timer.
            source->timer = us_create_timer(reinterpret_cast<us_loop_t*>(impl_->loop), 0, sizeof(Impl::Source*));
            if (!source->timer) throw std::bad_alloc();
            *static_cast<Impl::Source**>(us_timer_ext(source->timer)) = source.get();
        }
        // The timer event runs the normal post-handler. Registered sources own
        // state inspection and publication; no callback capture crosses expiry.
        us_timer_set(source->timer, [](us_timer_t* timer) {
            auto* source = *static_cast<Impl::Source**>(us_timer_ext(timer));
            source->timer = nullptr;
            us_timer_close(timer);
            // Only timer expiry or an explicit worker wake requests a source
            // scan; unrelated socket/timer iterations must not poll every source.
            source->post_handler_requested = true;
            source->owner->post_handler_pending = true;
        }, static_cast<int>(delay.count()), 0);
        return;
    }
    throw std::logic_error("Host completion source is absent");
}
void HostLoop::cancel_wakeup(void* key) {
    check_owner();
    for (const auto& source : impl_->sources) {
        if (!source || source->key != key) continue;
        if (source->timer) {
            us_timer_close(source->timer);
            source->timer = nullptr;
        }
        return;
    }
    throw std::logic_error("Host completion source is absent");
}
bool HostLoop::wakeup_armed(void* key) const {
    check_owner();
    for(const auto& source:impl_->sources)if(source && source->key==key)return source->timer!=nullptr;
    throw std::logic_error("Host completion source is absent");
}
bool HostLoop::has_pending_wake() const noexcept {
    return impl_->wake_pending.load(std::memory_order_acquire);
}
const std::atomic<bool>* HostLoop::native_yield_signal() const noexcept {
    return &impl_->wake_pending;
}
bool HostLoop::has_deferred_callbacks_for_current_wake() const noexcept {
    return impl_->loop->hasDeferredCallbacksForCurrentWake();
}
void HostLoop::request_post_handler_drain(void* key, bool completion_scan_preceded) noexcept {
    if (impl_->owner != std::this_thread::get_id()) std::terminate();
    for (const auto& source : impl_->sources) {
        if (!source || source->key != key) continue;
        source->post_handler_requested = true;
        source->post_handler_completion_scan_preceded = completion_scan_preceded;
        impl_->post_handler_pending = true;
        return;
    }
    std::terminate();
}
void HostLoop::wake() noexcept {
    impl_->wake_pending.store(true, std::memory_order_release);
    bool expected = false;
    if (!impl_->wake_signal_pending.compare_exchange_strong(
            expected, true, std::memory_order_acq_rel, std::memory_order_acquire)) return;
    if (impl_->profile_wake_signal.load(std::memory_order_relaxed)) {
        const auto generation = impl_->wake_generation_counter.fetch_add(
            1, std::memory_order_relaxed) + 1;
        impl_->wake_signal_generation.store(generation, std::memory_order_release);
        const auto started = std::chrono::steady_clock::now();
        const auto started_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
            started.time_since_epoch()).count();
        impl_->wake_signal_started_ns.store(started_ns, std::memory_order_release);
        impl_->wake_signal_returned_ns.store(0, std::memory_order_release);
        us_wakeup_loop(reinterpret_cast<us_loop_t*>(impl_->loop));
        const auto returned_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
        impl_->wake_signal_returned_ns.store(returned_ns, std::memory_order_release);
    } else {
        us_wakeup_loop(reinterpret_cast<us_loop_t*>(impl_->loop));
    }
}
void HostLoop::detach_service() noexcept {
    if (impl_->owner != std::this_thread::get_id() || !impl_->services) std::terminate();
    --impl_->services;
}
}

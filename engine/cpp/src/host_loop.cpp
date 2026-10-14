#include "vj/host_loop.hpp"
#include "Loop.h"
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
    std::mutex mutex;
    std::vector<std::function<void()>> callbacks;
    std::exception_ptr failure;
    struct Source {
        void* key;
        std::function<void()> drain;
        us_timer_t* timer = nullptr;
        Source(void* identity, std::function<void()> callback)
            : key(identity), drain(std::move(callback)) {}
        ~Source() { if (timer) us_timer_close(timer); }
    };
    std::vector<std::shared_ptr<Source>> sources;
};
HostLoop::HostLoop() {
    if (host_loop_live) throw std::logic_error("One program host loop is permitted per owner thread");
    auto state = std::make_unique<Impl>();
    state->loop = uWS::Loop::get();
    if (!state->loop) throw std::bad_alloc();
    try {
        state->loop->addPostHandler(state.get(), [owner = state.get()](auto*) {
            std::vector<std::function<void()>> callbacks;
            { std::lock_guard lock(owner->mutex); callbacks.swap(owner->callbacks); }
            for (auto& callback : callbacks) {
                try { callback(); }
                catch (...) { if (!owner->failure) owner->failure = std::current_exception(); }
            }
            const auto source_count = owner->sources.size();
            for (std::size_t index = 0; index < source_count; ++index) {
                // Retain the callback while it may unregister itself or add a
                // service. New sources start at the next post-handler turn.
                auto source = owner->sources[index];
                if (!source) continue;
                try { source->drain(); }
                catch (...) { if (!owner->failure) owner->failure = std::current_exception(); }
            }
            std::erase(owner->sources, nullptr);
        });
    } catch (...) { state->loop->free(); throw; }
    impl_ = std::move(state);
    host_loop_live = true;
}
HostLoop::~HostLoop() {
    if (!impl_) return;
    if (impl_->owner != std::this_thread::get_id() || impl_->services ||
        impl_->pending || impl_->running || !impl_->sources.empty()) std::terminate();
    impl_->loop->removePostHandler(impl_.get());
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
    us_wakeup_loop(reinterpret_cast<us_loop_t*>(impl_->loop));
}
void HostLoop::attach_service() {
    check_owner();
    if (impl_->services == std::numeric_limits<std::size_t>::max())
        throw std::overflow_error("Program host service count overflow");
    ++impl_->services;
}
void HostLoop::watch(void* key, std::function<void()> drain) {
    check_owner();
    if (!key || !drain)
        throw std::logic_error("Host completion source registration is invalid");
    for (const auto& source : impl_->sources)
        if (source && source->key == key) throw std::logic_error("Host completion source already registered");
    impl_->sources.push_back(std::make_shared<Impl::Source>(key, std::move(drain)));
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
void HostLoop::wake() noexcept {
    us_wakeup_loop(reinterpret_cast<us_loop_t*>(impl_->loop));
}
void HostLoop::detach_service() noexcept {
    if (impl_->owner != std::this_thread::get_id() || !impl_->services) std::terminate();
    --impl_->services;
}
}

#pragma once

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

namespace vj::engine::cpp {

// A wake signals authoritative queued storage; it may coalesce and must not
// allocate, throw, execute managed code or reenter the inbox.
class NativeCompletionWake {
public:
    virtual ~NativeCompletionWake() = default;
    virtual void notify() noexcept = 0;
};

// Payloads must own native data only. Moves/destruction must not call the VM
// or reenter this inbox. The type traits enforce exception safety, not that
// native-only contract. Managed Task/root/resource leases belong to the loop.
template<class Payload>
requires (std::is_nothrow_move_constructible_v<Payload> &&
          std::is_nothrow_destructible_v<Payload>)
class NativeCompletionInbox final {
    static constexpr std::uint32_t none = UINT32_MAX;
public:
    enum class Outcome { Success, Failed, Cancelled, Abandoned };
private:
    enum class Phase { Free, Reserved, Ready, Retired };
    struct Slot {
        std::uint64_t generation = 1;
        Phase phase = Phase::Free;
        bool cancel_requested = false;
        Outcome outcome = Outcome::Abandoned;
        std::int32_t failure = 0;
        std::uint32_t next = none;
        std::optional<Payload> payload;
    };
    struct State {
        std::mutex mutex;
        std::condition_variable changed;
        std::vector<Slot> slots;
        std::vector<std::uint32_t> free;
        std::uint32_t first = none, last = none;
        std::uint32_t producers = 0, queued = 0;
        bool closed = false;
        std::shared_ptr<NativeCompletionWake> wake;
        explicit State(std::uint32_t capacity) : slots(capacity) {
            free.reserve(capacity);
            for (std::uint32_t i = capacity; i; --i) free.push_back(i - 1);
        }
        Slot* reserved(std::uint32_t index, std::uint64_t generation) noexcept {
            if (index >= slots.size()) return nullptr;
            auto& slot = slots[index];
            return slot.phase == Phase::Reserved && slot.generation == generation ? &slot : nullptr;
        }
        // Caller holds mutex. Queue links and storage were reserved at creation.
        bool publish(std::uint32_t index, std::uint64_t generation,
                     Outcome outcome, std::int32_t failure, Payload* payload) {
            auto* slot = reserved(index, generation);
            if (!slot) return false;
            slot->outcome = slot->cancel_requested ? Outcome::Cancelled : outcome;
            slot->failure = slot->cancel_requested ? 0 : failure;
            if (slot->outcome == Outcome::Success) slot->payload.emplace(std::move(*payload));
            slot->phase = Phase::Ready;
            if (last != none) slots[last].next = index; else first = index;
            last = index;
            --producers; ++queued;
            return true;
        }
        void close_locked() noexcept {
            closed = true;
            for (auto& slot : slots) {
                if (slot.phase == Phase::Reserved) slot.cancel_requested = true;
                if (slot.phase == Phase::Ready) {
                    slot.outcome = Outcome::Cancelled;
                    slot.failure = 0;
                }
            }
        }
    };
public:
    class Handle final {
        friend class NativeCompletionInbox;
        std::weak_ptr<State> state_;
        std::uint32_t index_ = none;
        std::uint64_t generation_ = 0;
        Handle(const std::shared_ptr<State>& state, std::uint32_t index, std::uint64_t generation)
            : state_(state), index_(index), generation_(generation) {}
    public:
        Handle() = default;
        // An ordinal is not a capability; consumers must compare the complete
        // issued handle before acting on a dense operation-table entry.
        std::uint32_t slot() const noexcept { return index_; }
        bool operator==(const Handle& other) const noexcept {
            return !state_.owner_before(other.state_) && !other.state_.owner_before(state_) &&
                index_ == other.index_ && generation_ == other.generation_;
        }
    };
    class Ticket final {
        friend class NativeCompletionInbox;
        Handle handle_;
        bool active_ = false;
        explicit Ticket(Handle handle) : handle_(std::move(handle)), active_(true) {}
        bool publish(Outcome outcome, std::int32_t failure, Payload* payload) {
            if (!active_) return false;
            const auto state = handle_.state_.lock();
            if (!state) { active_ = false; return false; }
            bool accepted;
            std::shared_ptr<NativeCompletionWake> wake;
            {
                std::lock_guard lock(state->mutex);
                accepted = state->publish(handle_.index_, handle_.generation_, outcome, failure, payload);
                if (accepted) wake = state->wake;
            }
            if (accepted) { active_ = false; state->changed.notify_one(); if (wake) wake->notify(); }
            return accepted;
        }
        void abandon() noexcept {
            if (active_) (void)publish(Outcome::Abandoned, 0, nullptr);
        }
    public:
        Ticket(const Ticket&) = delete;
        Ticket& operator=(const Ticket&) = delete;
        Ticket(Ticket&& other) noexcept
            : handle_(std::move(other.handle_)), active_(std::exchange(other.active_, false)) {}
        Ticket& operator=(Ticket&& other) noexcept {
            if (this != &other) {
                abandon(); handle_ = std::move(other.handle_);
                active_ = std::exchange(other.active_, false);
            }
            return *this;
        }
        ~Ticket() { abandon(); }
        // One producer owns each ticket; concurrent access to a single ticket
        // is not supported. Different tickets can publish concurrently.
        // EVERY terminal action, including destruction, must follow the end of
        // native work and borrowed-resource use. Keeping a posted ticket alive
        // does not retain producer accounting or delay resource retirement.
        bool post(Payload&& payload) { return publish(Outcome::Success, 0, &payload); }
        bool fail(std::int32_t native_error) { return publish(Outcome::Failed, native_error, nullptr); }
        std::optional<bool> cancellation_requested() const {
            if (!active_) return std::nullopt;
            const auto state = handle_.state_.lock();
            if (!state) return std::nullopt;
            std::lock_guard lock(state->mutex);
            const auto* slot = state->reserved(handle_.index_, handle_.generation_);
            return slot ? std::optional<bool>(slot->cancel_requested) : std::nullopt;
        }
        bool acknowledge_cancel() {
            if (!active_) return false;
            const auto state = handle_.state_.lock();
            if (!state) { active_ = false; return false; }
            bool accepted;
            std::shared_ptr<NativeCompletionWake> wake;
            {
                std::lock_guard lock(state->mutex);
                const auto* slot = state->reserved(handle_.index_, handle_.generation_);
                accepted = slot && slot->cancel_requested && state->publish(
                    handle_.index_, handle_.generation_, Outcome::Cancelled, 0, nullptr);
                if (accepted) wake = state->wake;
            }
            if (accepted) { active_ = false; state->changed.notify_one(); if (wake) wake->notify(); }
            return accepted;
        }
        bool discard_reserved() {
            if (!active_) return false;
            const auto state = handle_.state_.lock();
            if (!state) { active_ = false; return false; }
            bool discarded = false;
            {
                std::lock_guard lock(state->mutex);
                if (state->reserved(handle_.index_, handle_.generation_)) {
                    auto& slot = state->slots[handle_.index_];
                    if (slot.generation != UINT64_MAX) {
                        ++slot.generation;
                        slot.phase = Phase::Free;
                        slot.cancel_requested = false;
                        slot.next = none;
                        state->free.push_back(handle_.index_);
                        discarded = true;
                    } else {
                        slot.phase = Phase::Retired;
                        discarded = true;
                    }
                    --state->producers;
                }
            }
            active_ = false;
            if (discarded) state->changed.notify_one();
            return discarded;
        }
    };
    struct Reservation { Handle handle; Ticket ticket; };
    struct Delivery { Handle handle; Outcome outcome; std::int32_t failure; std::optional<Payload> payload; };
    struct Statistics {
        std::uint32_t producers, queued;
        bool closed;
        bool quiescent() const noexcept { return producers == 0 && queued == 0; }
    };
private:
    std::shared_ptr<State> state_;
    const std::thread::id thread_ = std::this_thread::get_id();
    bool enter(std::string& error) const {
        error.clear();
        if (thread_ != std::this_thread::get_id()) {
            error = "native inbox owner operation requires its execution thread"; return false;
        }
        return true;
    }
public:
    explicit NativeCompletionInbox(std::uint32_t capacity) {
        if (!capacity) throw std::invalid_argument("native inbox capacity must be positive");
        state_ = std::make_shared<State>(capacity);
    }
    NativeCompletionInbox(const NativeCompletionInbox&) = delete;
    NativeCompletionInbox& operator=(const NativeCompletionInbox&) = delete;
    ~NativeCompletionInbox() {
        // Native state can outlive this owner during an in-flight publication;
        // no managed owner is retained. This is not physical worker shutdown.
        std::lock_guard lock(state_->mutex);
        state_->close_locked();
    }
    bool set_wakeup(std::shared_ptr<NativeCompletionWake> wake, std::string& error) {
        if (!enter(error)) return false;
        std::shared_ptr<NativeCompletionWake> ready;
        {
            std::lock_guard lock(state_->mutex);
            state_->wake = std::move(wake);
            if (state_->first != none) ready = state_->wake;
        }
        // Late registration must observe previously published storage too.
        if (ready) ready->notify();
        return true;
    }
    std::optional<Reservation> reserve(std::string& error) {
        if (!enter(error)) return std::nullopt;
        std::lock_guard lock(state_->mutex);
        if (state_->closed || state_->free.empty()) {
            error = state_->closed ? "native inbox is closed" : "native inbox capacity exhausted";
            return std::nullopt;
        }
        const auto index = state_->free.back(); state_->free.pop_back();
        auto& slot = state_->slots[index]; slot.phase = Phase::Reserved;
        slot.cancel_requested = false; slot.failure = 0; slot.next = none;
        ++state_->producers;
        Handle handle(state_, index, slot.generation);
        return Reservation{handle, Ticket(handle)};
    }
    bool cancel(const Handle& handle, std::string& error) {
        if (!enter(error)) return false;
        if (handle.state_.lock().get() != state_.get()) {
            error = "native cancellation has a foreign channel"; return false;
        }
        std::lock_guard lock(state_->mutex);
        if (handle.index_ >= state_->slots.size()) return false;
        auto& slot = state_->slots[handle.index_];
        if (slot.generation != handle.generation_) return false;
        if (slot.phase == Phase::Reserved) { slot.cancel_requested = true; return true; }
        if (slot.phase == Phase::Ready) { slot.outcome = Outcome::Cancelled; slot.failure = 0; return true; }
        return false;
    }
    std::optional<Delivery> pop(std::string& error) {
        if (!enter(error)) return std::nullopt;
        std::optional<Delivery> delivery;
        {
            std::lock_guard lock(state_->mutex);
            const auto index = state_->first;
            if (index == none) return std::nullopt;
            auto& slot = state_->slots[index];
            delivery.emplace(Delivery{Handle(state_, index, slot.generation), slot.outcome,
                                      slot.failure, std::move(slot.payload)});
            slot.payload.reset();
            state_->first = slot.next;
            if (state_->first == none) state_->last = none;
            slot.next = none; --state_->queued;
            if (slot.generation == UINT64_MAX) slot.phase = Phase::Retired;
            else {
                ++slot.generation; slot.phase = Phase::Free; state_->free.push_back(index);
            }
        }
        if (delivery->outcome != Outcome::Success) delivery->payload.reset();
        return delivery;
    }
    bool close(std::string& error) {
        if (!enter(error)) return false;
        { std::lock_guard lock(state_->mutex); state_->close_locked(); }
        state_->changed.notify_one(); return true;
    }
    std::optional<Statistics> statistics(std::string& error) const {
        if (!enter(error)) return std::nullopt;
        std::lock_guard lock(state_->mutex);
        return Statistics{state_->producers, state_->queued, state_->closed};
    }
    // False means no delivery, not cancellation or shutdown acknowledgement.
    template<class Rep, class Period>
    bool wait_for(std::chrono::duration<Rep, Period> timeout, std::string& error) {
        if (!enter(error)) return false;
        std::unique_lock lock(state_->mutex);
        state_->changed.wait_for(lock, timeout, [&] {
            return state_->first != none || state_->producers == 0;
        });
        return state_->first != none;
    }
};

} // namespace vj::engine::cpp

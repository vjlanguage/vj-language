#pragma once
#include "vj/native_abi.h"
#include <cstdint>
#include <map>
#include <memory>
#include <chrono>

namespace vj::engine::cpp {
struct NativeAdmissionObservation {
    // Numeric diagnostic state only; these values never select work.
    enum class Phase : unsigned { None, Ready, InFlight, Expired, Revoked, OwnerExpired, Pending };
    std::uint64_t id=0, deadline_remaining_ns=0, occupancy_remaining_ns=0;
    Phase phase=Phase::None;
};
// Owner-thread scheduling state; contains neither a native lease nor GC roots.
class NativeAdmissionTurn final {
public:
    using Clock = std::chrono::steady_clock;
    static constexpr auto quantum = std::chrono::milliseconds(10);
    NativeAdmissionTurn(const std::shared_ptr<void>& issuer, const std::shared_ptr<void>& resource,
        std::uint64_t observation_id=0)
        : issuer_(issuer), resource_(resource), observation_id_(observation_id) {}
    NativeAdmissionObservation observe(Clock::time_point now=Clock::now()) const noexcept {
        using Phase=NativeAdmissionObservation::Phase;
        const auto boundary=reserved_ ? pending_deadline_ : deadline_;
        const auto deadline=started_ || reserved_ ? (now<boundary ? boundary-now : Clock::duration::zero()) : quantum;
        const auto remaining=quantum-occupancy_;
        const auto phase=!active_ ? Phase::Revoked :
            issuer_.expired() || resource_.expired() ? Phase::OwnerExpired :
            !deadline.count() || !remaining.count() ? Phase::Expired :
            reserved_ ? Phase::Pending : consumed_ ? Phase::InFlight : Phase::Ready;
        return {observation_id_,static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(deadline).count()),
            static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(remaining).count()),phase};
    }
    bool available(Clock::time_point now = Clock::now()) const noexcept {
        return active_ && !consumed_ && !issuer_.expired() && !resource_.expired() &&
            occupancy_ < quantum && (!started_ || now < deadline_);
    }
    bool matches(const std::shared_ptr<void>& issuer, const std::shared_ptr<void>& resource) const noexcept {
        return available() && belongs_to(issuer, resource);
    }
    bool belongs_to(const std::shared_ptr<void>& issuer, const std::shared_ptr<void>& resource) const noexcept {
        return issuer_.lock() == issuer && resource_.lock() == resource;
    }
    bool consume(const std::shared_ptr<void>& issuer, const std::shared_ptr<void>& resource,
        Clock::time_point now = Clock::now(), std::uint64_t job=0) noexcept {
        if (!available(now) || issuer_.lock() != issuer || resource_.lock() != resource) return false;
        if (!started_) { started_ = true; deadline_ = now + quantum; }
        consumed_ = true; claimant_=job; return true;
    }
    bool reserve_tracking(const std::shared_ptr<void>& issuer, const std::shared_ptr<void>& resource,
        std::uint64_t job, Clock::time_point now=Clock::now()) noexcept {
        if(!job || !available(now) || !belongs_to(issuer,resource))return false;
        pending_deadline_=started_?deadline_:now+quantum;
        claimant_=job;consumed_=true;reserved_=true;return true;
    }
    bool tracking_live(std::uint64_t job, Clock::time_point now=Clock::now()) const noexcept {
        return active_ && reserved_ && consumed_ && claimant_==job && now<pending_deadline_ &&
            occupancy_<quantum && !issuer_.expired() && !resource_.expired();
    }
    bool accept_tracking(std::uint64_t job, Clock::time_point now=Clock::now()) noexcept {
        if(!consumed_ || !reserved_ || claimant_!=job)return false;
        if(!tracking_live(job,now)) { expire();return false; }
        reserved_=false;
        if(!started_) { started_=true;deadline_=now+quantum; }
        return true;
    }
    bool in_flight() const noexcept { return consumed_ && !reserved_; }
    std::uint64_t claimed_job() const noexcept { return claimant_; }
    void expire_unclaimed() noexcept { if (!consumed_) expire(); }
    void charge(std::chrono::nanoseconds duration, std::uint64_t job=0) noexcept {
        if(!consumed_ || reserved_ || claimant_!=job)std::terminate();
        if (duration >= quantum - occupancy_) occupancy_ = quantum;
        else if (duration.count() > 0) occupancy_ += duration;
    }
    bool complete(Clock::time_point now = Clock::now(), std::uint64_t job=0) noexcept {
        if (!consumed_ || reserved_ || claimant_!=job) return false;
        consumed_ = false;claimant_=0;
        if (!available(now)) { expire(); return false; }
        return true;
    }
    void expire() noexcept { active_ = false; }
private:
    std::weak_ptr<void> issuer_, resource_;
    bool active_ = true, consumed_ = false;
    bool started_ = false, reserved_=false;
    std::uint64_t claimant_=0;
    Clock::time_point deadline_{}, pending_deadline_{};
    std::chrono::nanoseconds occupancy_{};
    const std::uint64_t observation_id_;
};
// Only the exact bounded turn may continue displacing an ordinary queue head.
// Its expiration never lets another turn renew that head's fairness debt.
class NativeAdmissionFairness final {
    struct Debt { std::uint64_t head = 0; std::weak_ptr<NativeAdmissionTurn> turn; };
public:
    bool permits(const std::shared_ptr<void>& resource, std::uint64_t head,
        const std::shared_ptr<NativeAdmissionTurn>& turn) {
        std::erase_if(bypassed_, [](const auto& entry) { return entry.first.expired(); });
        if (!head) return true;
        const auto found = bypassed_.find(std::weak_ptr<void>(resource));
        return found == bypassed_.end() || found->second.head != head ||
            (turn->available() && found->second.turn.lock() == turn);
    }
    class Reservation {
        friend class NativeAdmissionFairness;
        std::shared_ptr<void> resource_;
        Debt* destination_;
        std::uint64_t head_;
        std::shared_ptr<NativeAdmissionTurn> turn_;
        Reservation(const std::shared_ptr<void>& resource, Debt* destination, std::uint64_t head,
            const std::shared_ptr<NativeAdmissionTurn>& turn)
            : resource_(resource), destination_(destination), head_(head), turn_(turn) {}
    public:
        // The fairness owner must outlive this synchronous admission reservation.
        void commit() noexcept { if (destination_) { destination_->head = head_; destination_->turn = turn_; } }
    };
    Reservation prepare(const std::shared_ptr<void>& resource, std::uint64_t head,
        const std::shared_ptr<NativeAdmissionTurn>& turn) {
        if (!head) return Reservation(resource, nullptr, 0, turn);
        auto [entry, inserted] = bypassed_.try_emplace(std::weak_ptr<void>(resource));
        (void)inserted;
        return Reservation(resource, &entry->second, head, turn);
    }
private:
    std::map<std::weak_ptr<void>, Debt, std::owner_less<std::weak_ptr<void>>> bypassed_;
};
VjStatus settle_native_task_with_turn(void* scheduler, VjValue external, VjValue result,
    const std::shared_ptr<NativeAdmissionTurn>& turn, bool* offered,
    char* error, std::uint64_t error_size) noexcept;
std::shared_ptr<NativeAdmissionTurn> current_native_continuation(void* scheduler) noexcept;
NativeAdmissionObservation observe_current_native_admission(void* scheduler) noexcept;
} // namespace vj::engine::cpp

#ifndef VJ_CPP_COMPONENT_CANDIDATE_RETRY_HPP
#define VJ_CPP_COMPONENT_CANDIDATE_RETRY_HPP

#include <chrono>
#include <cstdint>

namespace vj::engine::cpp {

// Owner-thread policy; generation identity is only a retry hint and never
// replaces the checked candidate's publication proofs.
class ComponentCandidateRetry final {
public:
    using Clock = std::chrono::steady_clock;
    using TimePoint = Clock::time_point;
    static constexpr unsigned max_attempts_per_epoch = 2;
    static constexpr auto pressure_delay = std::chrono::seconds(1);

    [[nodiscard]] bool eligible(std::uint64_t epoch, TimePoint now) const noexcept {
        if (!attempted_) return true;
        if (epoch == UINT64_MAX) return false;
        // A generation change cannot make memory pressure disappear. Keep the
        // cooldown across generations to avoid rapid retries during churn.
        if (pressure_ && now < retry_after_) return false;
        if (epoch != epoch_) return true;
        return pressure_ && attempts_ < max_attempts_per_epoch;
    }
    void submitted(std::uint64_t epoch) noexcept {
        if (!attempted_ || epoch != epoch_) { epoch_ = epoch; attempts_ = 0; }
        attempted_ = true;
        if (attempts_ < max_attempts_per_epoch) ++attempts_;
        pressure_ = false;
    }
    void out_of_memory(TimePoint now) noexcept {
        pressure_ = true;
        retry_after_ = now > TimePoint::max() - pressure_delay
            ? TimePoint::max() : now + pressure_delay;
    }
private:
    bool attempted_ = false;
    bool pressure_ = false;
    unsigned attempts_ = 0;
    std::uint64_t epoch_ = 0;
    TimePoint retry_after_{};
};

} // namespace vj::engine::cpp
#endif

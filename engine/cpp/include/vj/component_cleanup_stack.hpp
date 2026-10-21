#pragma once

#include <cstdint>
#include <optional>
#include <new>
#include <string>
#include <vector>

namespace vj::engine::cpp {

// Scheduler-owned cleanup registration state.  It deliberately contains only
// authenticated checked-body identities; it never stores AST pointers or
// invokes a cleanup body itself. Frame execution will consume the returned
// region and join it before terminal storage is released; that integration is
// kept explicit at the scheduler boundary.
class ComponentCleanupStack final {
public:
    struct Region final {
        std::uint32_t identity = UINT32_MAX;
        std::uint32_t body_function = UINT32_MAX;
        std::uint32_t body_block = UINT32_MAX;
        // The lexical registration block is authenticated by the checked
        // body when available. UINT32_MAX preserves the primitive's legacy
        // test construction until CFG emission supplies the parent edge.
        std::uint32_t parent_block = UINT32_MAX;
        bool asynchronous = false;
        std::uint64_t registration = UINT64_MAX;
    };

    enum class State { Open, Unwinding, Settled, Failed };

private:
    std::vector<Region> regions_;
    State state_ = State::Open;
    bool cancellation_requested_ = false;
    bool cancellation_masked_ = false;
    std::uint64_t next_registration_ = 0;

public:
    [[nodiscard]] State state() const noexcept { return state_; }
    [[nodiscard]] bool cancellation_requested() const noexcept {
        return cancellation_requested_;
    }
    [[nodiscard]] bool cancellation_masked() const noexcept {
        return cancellation_masked_;
    }
    [[nodiscard]] bool empty() const noexcept { return regions_.empty(); }
    [[nodiscard]] std::optional<Region> active_region() const noexcept {
        if (state_ != State::Unwinding || regions_.empty()) return std::nullopt;
        return regions_.back();
    }
    template<class Visitor>
    void for_each_region(Visitor&& visitor) const {
        for (const auto& region : regions_) visitor(region);
    }

    bool register_region(Region region, std::string& error) {
        error.clear();
        if (state_ != State::Open) {
            error = "cleanup registration requires an open cleanup scope";
            return false;
        }
        if (region.identity == UINT32_MAX || region.body_function == UINT32_MAX ||
            region.body_block == UINT32_MAX) {
            error = "cleanup registration requires authenticated checked identities";
            return false;
        }
        if (next_registration_ == UINT64_MAX) {
            error = "cleanup registration token space exhausted";
            return false;
        }
        try {
            region.registration = next_registration_++;
            regions_.push_back(region);
            return true;
        } catch (const std::bad_alloc&) {
            error = "cleanup registration allocation failed before ownership transfer";
            return false;
        }
    }

    bool request_cancellation(std::string& error) {
        error.clear();
        if (state_ == State::Settled && cancellation_requested_) return true;
        if (state_ == State::Settled || state_ == State::Failed) {
            error = "cleanup cancellation is already terminal";
            return false;
        }
        cancellation_requested_ = true;
        return true;
    }

    // Enter unwind once. Repeated cancellation observes the same current
    // region and cannot restart or reorder cleanup.
    std::optional<Region> begin_unwind(std::string& error) {
        error.clear();
        if (state_ == State::Failed || state_ == State::Settled) return std::nullopt;
        if (state_ == State::Open) state_ = State::Unwinding;
        if (regions_.empty()) {
            state_ = State::Settled;
            return std::nullopt;
        }
        cancellation_masked_ = true;
        return regions_.back();
    }

    // The caller must invoke this only after the returned region has reached a
    // terminal result, including an awaited cleanup task.
    std::optional<Region> complete_region(std::uint32_t expected_identity,
                                          std::uint64_t expected_registration,
                                          std::string& error) {
        error.clear();
        if (state_ != State::Unwinding || regions_.empty()) {
            error = "cleanup completion has no active unwind region";
            return std::nullopt;
        }
        if (regions_.back().identity != expected_identity ||
            regions_.back().registration != expected_registration) {
            error = "cleanup completion does not match the active unwind region";
            return std::nullopt;
        }
        regions_.pop_back();
        if (regions_.empty()) {
            state_ = State::Settled;
            cancellation_masked_ = false;
            return std::nullopt;
        }
        return regions_.back();
    }

    bool fail(std::string& error) {
        error.clear();
        if (state_ == State::Settled) {
            error = "cleanup failure arrived after settlement";
            return false;
        }
        state_ = State::Failed;
        cancellation_masked_ = false;
        return true;
    }
    bool abort_remaining(std::string& error) {
        error.clear();
        if (state_ == State::Settled) {
            error = "cleanup abort arrived after settlement";
            return false;
        }
        regions_.clear();
        state_ = State::Failed;
        cancellation_masked_ = false;
        return true;
    }
};

} // namespace vj::engine::cpp

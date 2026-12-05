#pragma once

#include <algorithm>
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
        bool lexical_scope = false;
        std::uint32_t exception_landing = 0;
    };

    enum class State { Open, Unwinding, Settled, Failed };

private:
    std::vector<Region> regions_;
    State state_ = State::Open;
    bool cancellation_requested_ = false;
    bool cancellation_masked_ = false;
    std::uint64_t next_registration_ = 0;
    struct Unwind final {
        std::optional<std::size_t> scoped_floor;
        std::uint64_t active_registration;
        std::uint32_t exception_origin;
        std::uint32_t exception_landing;
    };
    std::optional<Unwind> unwind_;
    std::vector<Unwind> suspended_;

    auto active_position() const noexcept {
        return std::find_if(regions_.cbegin(), regions_.cend(), [&](const auto& region) {
            return region.registration == unwind_->active_registration;
        });
    }

public:
    [[nodiscard]] State state() const noexcept { return state_; }
    [[nodiscard]] bool cancellation_requested() const noexcept {
        return cancellation_requested_;
    }
    [[nodiscard]] bool cancellation_masked() const noexcept {
        return cancellation_masked_;
    }
    [[nodiscard]] bool empty() const noexcept { return regions_.empty(); }
    [[nodiscard]] std::optional<std::uint32_t> innermost_scope() const noexcept {
        const auto found = std::find_if(regions_.rbegin(), regions_.rend(),
            [](const auto& region) { return region.lexical_scope; });
        return found == regions_.rend() ? std::nullopt : std::optional(found->identity);
    }
    [[nodiscard]] std::uint32_t exception_origin() const noexcept {
        return unwind_ ? unwind_->exception_origin : UINT32_MAX;
    }
    [[nodiscard]] std::uint32_t exception_landing() const noexcept {
        return unwind_ ? unwind_->exception_landing : 0;
    }
    [[nodiscard]] std::optional<Region> active_region() const noexcept {
        if (!unwind_) return std::nullopt;
        const auto active = active_position();
        return active == regions_.cend() ? std::nullopt : std::optional(*active);
    }
    template<class Visitor>
    void for_each_region(Visitor&& visitor) const {
        for (const auto& region : regions_) visitor(region);
    }

    bool register_region(Region region, std::string& error) {
        error.clear();
        if (state_ != State::Open && state_ != State::Unwinding) {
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
        if (unwind_) return active_region();
        if (regions_.empty()) {
            state_ = State::Settled;
            return std::nullopt;
        }
        cancellation_masked_ = true;
        state_ = State::Unwinding;
        unwind_ = Unwind{std::nullopt, regions_.back().registration, regions_.back().parent_block, 0};
        return regions_.back();
    }
    std::optional<Region> begin_scoped_unwind(std::uint32_t site, std::string& error) {
        error.clear();
        if (state_ == State::Open || state_ == State::Unwinding) {
            const auto floor = unwind_ ? static_cast<std::size_t>(active_position() - regions_.cbegin()) + 1 : 0;
            for (auto index = regions_.size(); index > floor; --index) {
                if (regions_[index - 1].identity != site) continue;
                if (unwind_) suspended_.push_back(*unwind_);
                const auto& scope = regions_[index - 1];
                unwind_ = Unwind{index - 1, regions_.back().registration, scope.parent_block, scope.exception_landing};
                state_ = State::Unwinding;
                cancellation_masked_ = true;
                return regions_.back();
            }
        }
        error = "checked scope cleanup requires its active registration";
        return std::nullopt;
    }

    // The caller must invoke this only after the returned region has reached a
    // terminal result, including an awaited cleanup task.
    std::optional<Region> complete_region(std::uint32_t expected_identity,
                                          std::uint64_t expected_registration,
                                          std::string& error) {
        error.clear();
        if (state_ != State::Unwinding || !unwind_) {
            error = "cleanup completion has no active unwind region";
            return std::nullopt;
        }
        const auto active = active_position();
        if (active == regions_.cend() || active->identity != expected_identity ||
            active->registration != expected_registration) {
            error = "cleanup completion does not match the active unwind region";
            return std::nullopt;
        }
        regions_.erase(active);
        if (regions_.size() > unwind_->scoped_floor.value_or(0)) {
            unwind_->active_registration = regions_.back().registration;
            return regions_.back();
        }
        if (!suspended_.empty()) {
            unwind_ = suspended_.back();
            suspended_.pop_back();
            return std::nullopt;
        }
        state_ = unwind_->scoped_floor ? State::Open : State::Settled;
        cancellation_masked_ = false;
        unwind_.reset();
        return std::nullopt;
    }

    bool fail(std::string& error) {
        error.clear();
        if (state_ == State::Settled) {
            error = "cleanup failure arrived after settlement";
            return false;
        }
        state_ = State::Failed;
        unwind_.reset();
        suspended_.clear();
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
        unwind_.reset();
        suspended_.clear();
        state_ = State::Failed;
        cancellation_masked_ = false;
        return true;
    }
};

} // namespace vj::engine::cpp

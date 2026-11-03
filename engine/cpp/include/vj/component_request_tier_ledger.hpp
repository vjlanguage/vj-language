#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <limits>
#include <thread>

namespace vj::engine::cpp {

// Bounded diagnostic data only. The caller owns the admission and causal
// identity proof; this ledger never infers it from a cancellation scope.
template <std::size_t Capacity>
class ComponentRequestTierLedger final {
public:
    struct Identity {
        std::uint64_t request = 0;
        std::uint32_t owner = 0;
        std::size_t slot = 0;
        std::uint64_t generation = 0;
        bool operator==(const Identity&) const = default;
    };
    struct Entry {
        Identity identity;
        std::uint32_t function;
        std::array<std::uint64_t, 3> instructions{};
        std::array<std::uint64_t, 3> borrowed_instructions{};
        bool abort_captured = false;
        std::array<std::uint64_t, 3> abort_instructions{};
        std::array<std::uint64_t, 3> abort_borrowed_instructions{};
    };

private:
    std::thread::id thread_ = std::this_thread::get_id();
    std::array<Entry, Capacity> entries_{};
    std::size_t size_ = 0;
    const Identity* current_ = nullptr;
    bool incomplete_ = false;

    void check_thread() const noexcept {
        if (thread_ != std::this_thread::get_id()) std::terminate();
    }

public:
    class Scope final {
        ComponentRequestTierLedger& ledger_;
        Identity identity_;
        const Identity* previous_;
    public:
        Scope(ComponentRequestTierLedger& ledger, Identity identity) noexcept
            : ledger_(ledger), identity_(identity), previous_(ledger.current_) {
            ledger_.check_thread();
            if (!identity.request || !identity.owner || !identity.generation)
                ledger_.incomplete_ = true;
            ledger_.current_ = &identity_;
        }
        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;
        ~Scope() {
            ledger_.check_thread();
            if (ledger_.current_ != &identity_) std::terminate();
            ledger_.current_ = previous_;
        }
    };
    class Suspend final {
        ComponentRequestTierLedger& ledger_;
        const Identity* previous_;
    public:
        explicit Suspend(ComponentRequestTierLedger& ledger) noexcept
            : ledger_(ledger), previous_(ledger.current_) {
            ledger_.check_thread();
            ledger_.current_ = nullptr;
        }
        Suspend(const Suspend&) = delete;
        Suspend& operator=(const Suspend&) = delete;
        ~Suspend() {
            ledger_.check_thread();
            if (ledger_.current_ != nullptr) std::terminate();
            ledger_.current_ = previous_;
        }
    };

    void record(std::uint32_t function, unsigned tier, std::uint64_t count, bool borrowed = false) noexcept {
        check_thread();
        if (!count) return;
        if (!current_ || !current_->request || !current_->owner || !current_->generation || tier >= 3) {
            incomplete_ = true;
            return;
        }
        for (std::size_t i = 0; i < size_; ++i) {
            auto& entry = entries_[i];
            if (entry.identity == *current_ && entry.function == function) {
                auto& value = borrowed ? entry.borrowed_instructions[tier] : entry.instructions[tier];
                if (count > std::numeric_limits<std::uint64_t>::max() - value) {
                    incomplete_ = true;
                    return;
                }
                value += count;
                return;
            }
        }
        if (size_ == Capacity) {
            incomplete_ = true;
            return;
        }
        auto& entry = entries_[size_++];
        entry.identity = *current_;
        entry.function = function;
        (borrowed ? entry.borrowed_instructions : entry.instructions)[tier] = count;
    }

    bool incomplete() const noexcept { check_thread(); return incomplete_; }
    void mark_incomplete() noexcept { check_thread(); incomplete_ = true; }
    void capture_abort(Identity identity) noexcept {
        check_thread();
        if (!identity.request || !identity.owner || !identity.generation) {
            incomplete_ = true;
            return;
        }
        for (std::size_t i = 0; i < size_; ++i) {
            auto& item = entries_[i];
            if (item.identity != identity) continue;
            if (item.abort_captured) { incomplete_ = true; continue; }
            item.abort_captured = true;
            item.abort_instructions = item.instructions;
            item.abort_borrowed_instructions = item.borrowed_instructions;
        }
    }
    bool active() const noexcept { check_thread(); return current_ != nullptr; }
    std::size_t size() const noexcept { check_thread(); return size_; }
    const Entry& entry(std::size_t index) const noexcept {
        check_thread();
        if (index >= size_) std::terminate();
        return entries_[index];
    }
};

} // namespace vj::engine::cpp

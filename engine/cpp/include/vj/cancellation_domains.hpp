#pragma once

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace vj::engine::cpp {

// Single scheduler-thread owner. Worker acknowledgements must be posted to it.
class CancellationDomains final {
public:
    struct Identity {
        std::uint64_t owner = 0;
        std::uint32_t slot = 0;
        std::uint32_t generation = 0;
        std::uint64_t registry = 0;
        bool operator==(const Identity&) const = default;
    };
    enum class Pin { Task, NativeOperation, Capability };
    enum class State { Active, Draining, Quiescent };
    explicit CancellationDomains(std::uint64_t owner) : owner_(owner), registry_(next_registry()) {
        if (!owner) throw std::invalid_argument("cancellation owner must be nonzero");
    }
    CancellationDomains(const CancellationDomains&) = delete;
    CancellationDomains& operator=(const CancellationDomains&) = delete;

    std::optional<Identity> create(std::optional<Identity> parent = {}) {
        if (parent && (!find(*parent) || find(*parent)->state != State::Active)) return {};
        const auto slot = free_.empty() ? slots_.size() : free_.back();
        if (slot >= std::numeric_limits<std::uint32_t>::max()) return {};
        if (parent && find(*parent)->children == std::numeric_limits<std::uint64_t>::max()) return {};
        // Allocate before publishing either membership or a reusable slot.
        if (free_.empty()) slots_.emplace_back();
        else free_.pop_back();
        auto& entry = slots_[slot];
        entry.live = true;
        entry.parent = parent;
        entry.state = State::Active;
        if (parent) {
            auto& owner = *find(*parent);
            entry.next_sibling = owner.first_child;
            if (owner.first_child) slots_[*owner.first_child].previous_sibling = static_cast<std::uint32_t>(slot);
            owner.first_child = static_cast<std::uint32_t>(slot);
            ++owner.children;
            ++owner.pending_children;
        }
        return Identity{owner_, static_cast<std::uint32_t>(slot), entry.generation, registry_};
    }
    bool pin(Identity id, Pin kind) {
        auto* entry = find(id);
        if (!valid_pin(kind)) return false;
        if (!entry || (kind != Pin::Capability && entry->state != State::Active)) return false;
        auto& count = kind == Pin::Task ? entry->tasks :
            kind == Pin::NativeOperation ? entry->operations : entry->references;
        if (count == std::numeric_limits<std::uint64_t>::max()) return false;
        ++count;
        return true;
    }
    bool acknowledge(Identity id, Pin kind) noexcept {
        auto* entry = find(id);
        if (!entry || !valid_pin(kind)) return false;
        auto& count = kind == Pin::Task ? entry->tasks :
            kind == Pin::NativeOperation ? entry->operations : entry->references;
        if (!count) return false;
        --count;
        refresh(id.slot);
        return true;
    }
    bool cancel(Identity id, std::string_view cause) {
        const auto* initial=find(id);
        if (!initial) return false;
        if (initial->state!=State::Active) return true;
        // Build all throwing copies first: allocation failure cannot partially cancel.
        std::vector<std::pair<std::size_t, std::string>> pending;
        std::vector<std::uint32_t> work{id.slot};
        while (!work.empty()) {
            const auto slot = work.back();
            work.pop_back();
            auto& entry = slots_[slot];
            if (entry.state == State::Active) pending.emplace_back(slot, cause);
            for (auto child = entry.first_child; child; child = slots_[*child].next_sibling)
                work.push_back(*child);
        }
        for (auto& [slot, reason] : pending) {
            auto& entry = slots_[slot];
            entry.cause = std::move(reason);
            entry.state = State::Draining;
            refresh(slot);
        }
        return true;
    }
    std::optional<State> state(Identity id) const noexcept {
        const auto* entry = find(id);
        return entry ? std::optional{entry->state} : std::nullopt;
    }
    // Borrow valid only until the next registry mutation; copy before retaining.
    const std::string* cause(Identity id) const noexcept {
        const auto* entry = find(id);
        return entry && entry->state != State::Active ? &entry->cause : nullptr;
    }
    bool release(Identity id) {
        auto* entry = find(id);
        if (!entry || entry->tasks || entry->operations || entry->children || entry->references) return false;
        const bool reusable = entry->generation != std::numeric_limits<std::uint32_t>::max();
        if (reusable && free_.size() == free_.capacity())
            free_.reserve(std::min(free_.max_size(), free_.size() + free_.size() / 2 + 1));
        const auto parent = entry->parent;
        const bool pending = entry->state != State::Quiescent;
        if (parent) {
            auto& owner = *find(*parent);
            if (entry->previous_sibling) slots_[*entry->previous_sibling].next_sibling = entry->next_sibling;
            else owner.first_child = entry->next_sibling;
            if (entry->next_sibling) slots_[*entry->next_sibling].previous_sibling = entry->previous_sibling;
        }
        entry->previous_sibling.reset();
        entry->next_sibling.reset();
        entry->live = false;
        entry->parent.reset();
        entry->cause.clear();
        if (reusable) { ++entry->generation; free_.push_back(id.slot); }
        if (parent) {
            auto* owner = find(*parent);
            --owner->children;
            if (pending) --owner->pending_children;
            refresh(parent->slot);
        }
        return true;
    }
private:
    static bool valid_pin(Pin kind) noexcept {
        return kind == Pin::Task || kind == Pin::NativeOperation || kind == Pin::Capability;
    }
    static std::uint64_t next_registry() {
        static std::atomic<std::uint64_t> next{1};
        auto value = next.load(std::memory_order_relaxed);
        for (;;) {
            if (value == std::numeric_limits<std::uint64_t>::max())
                throw std::overflow_error("cancellation registry identities exhausted");
            if (next.compare_exchange_weak(value, value + 1, std::memory_order_relaxed))
                return value;
        }
    }
    struct Entry {
        std::uint32_t generation = 1;
        bool live = false;
        std::optional<Identity> parent;
        std::optional<std::uint32_t> first_child, previous_sibling, next_sibling;
        State state = State::Active;
        std::uint64_t tasks = 0, operations = 0, children = 0, pending_children = 0, references = 0;
        std::string cause;
    };
    Entry* find(Identity id) noexcept {
        if (id.owner != owner_ || id.registry != registry_ || id.slot >= slots_.size()) return nullptr;
        auto& entry = slots_[id.slot];
        return entry.live && id.generation == entry.generation ? &entry : nullptr;
    }
    const Entry* find(Identity id) const noexcept {
        return const_cast<CancellationDomains*>(this)->find(id);
    }
    void refresh(std::size_t slot) noexcept {
        for (;;) {
            auto& entry = slots_[slot];
            if (entry.state != State::Draining || entry.tasks || entry.operations || entry.pending_children)
                return;
            entry.state = State::Quiescent;
            if (!entry.parent) return;
            auto& parent = *find(*entry.parent);
            --parent.pending_children;
            slot = entry.parent->slot;
        }
    }
    std::uint64_t owner_;
    const std::uint64_t registry_;
    std::vector<Entry> slots_;
    std::vector<std::uint32_t> free_;
};
// Internal scheduler retirement observation; cancellation request is not completion.
bool scheduler_cancellation_quiescent(void* scheduler) noexcept;

} // namespace vj::engine::cpp

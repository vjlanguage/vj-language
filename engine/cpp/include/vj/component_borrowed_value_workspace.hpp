#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <span>
#include <vector>

namespace vj::engine::cpp {

// Reuses borrowed-value alias tables by frame depth. The job owns this
// workspace on one scheduler thread; each active frame depth has one row.
// Retiring a frame clears only the aliases bound by that activation.
class ComponentBorrowedValueWorkspace final {
    struct Row {
        std::vector<const std::uint64_t*> aliases;
        std::vector<std::size_t> bound_slots;
    };
    std::deque<Row> rows_;

public:
    [[nodiscard]] std::span<const std::uint64_t*> prepare(std::size_t depth,
        std::size_t value_count, std::size_t parameter_count) {
        while (rows_.size() <= depth) rows_.emplace_back();
        auto& row = rows_[depth];
        row.bound_slots.reserve(parameter_count);
        row.aliases.resize(value_count, nullptr);
        return {row.aliases.data(), row.aliases.size()};
    }

    // The caller supplies one admitted destination per parameter.
    void bind(std::size_t depth, std::size_t slot, const std::uint64_t* words) {
        auto& row = rows_[depth];
        row.bound_slots.push_back(slot);
        row.aliases[slot] = words;
    }

    void release(std::size_t depth) noexcept {
        if (depth >= rows_.size()) return;
        auto& row = rows_[depth];
        for (const auto slot : row.bound_slots) row.aliases[slot] = nullptr;
        row.bound_slots.clear();
    }

};

} // namespace vj::engine::cpp

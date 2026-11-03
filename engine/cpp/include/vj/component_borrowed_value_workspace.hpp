#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <span>
#include <vector>

namespace vj::engine::cpp {

// Reuses borrowed-value alias tables by frame depth. The job owns this
// workspace on one scheduler thread; each active frame depth has one row.
// Retiring a frame nulls every pointer before that row can be reused.
class ComponentBorrowedValueWorkspace final {
    std::deque<std::vector<const std::uint64_t*>> rows_;

public:
    [[nodiscard]] std::span<const std::uint64_t*> prepare(std::size_t depth,
        std::size_t value_count) {
        while (rows_.size() <= depth) rows_.emplace_back();
        auto& row = rows_[depth];
        row.assign(value_count, nullptr);
        return row;
    }

    void release(std::size_t depth) noexcept {
        if (depth >= rows_.size()) return;
        auto& row = rows_[depth];
        std::fill(row.begin(), row.end(), nullptr);
    }

};

} // namespace vj::engine::cpp

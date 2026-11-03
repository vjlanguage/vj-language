#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

// One-based type IDs are marked by scan generation. Reusing one dense table
// avoids per-record hash-set allocations while retaining bounded O(1) lookup.
class SemanticPackTypeMarks final {
    std::vector<std::uint32_t> generations_;
    std::uint32_t generation_ = 0;

public:
    explicit SemanticPackTypeMarks(std::size_t type_count) : generations_(type_count, 0) {}

    [[nodiscard]] std::uint32_t begin_record() noexcept {
        if (++generation_ == 0) {
            std::fill(generations_.begin(), generations_.end(), 0);
            generation_ = 1;
        }
        return generation_;
    }

    [[nodiscard]] bool mark_once(std::uint32_t one_based_id,
                                 std::uint32_t record_generation) noexcept {
        if (one_based_id == 0 || one_based_id > generations_.size() ||
            record_generation == 0 || record_generation != generation_ ||
            generations_[one_based_id - 1] == record_generation)
            return false;
        generations_[one_based_id - 1] = record_generation;
        return true;
    }
};

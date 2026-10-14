#ifndef VJ_TASK_READY_QUEUE_HPP
#define VJ_TASK_READY_QUEUE_HPP

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace vj::engine::cpp {

// Serialized scheduler storage. Reserving capacity preserves logical contents;
// reserved insertion lets the owning publication transaction commit without
// allocation. The owner excludes intervening mutation until that commit.
class TaskReadyQueue final {
    std::vector<std::uint32_t> storage_;
    std::size_t head_ = 0;
    std::size_t count_ = 0;

public:
    [[nodiscard]] bool empty() const noexcept { return count_ == 0; }
    [[nodiscard]] std::size_t size() const noexcept { return count_; }
    [[nodiscard]] std::uint32_t front() const noexcept {
        assert(count_ != 0);
        return storage_[head_];
    }

    void reserve_additional(std::size_t additional) {
        if (additional > storage_.max_size() - count_)
            throw std::length_error("Task ready queue exceeds its storage limit");
        const auto needed = count_ + additional;
        if (needed <= storage_.size()) return;
        const auto doubled = storage_.size() <= storage_.max_size() / 2
            ? storage_.size() * 2 : storage_.max_size();
        std::vector<std::uint32_t> next(std::max(needed, std::max<std::size_t>(doubled, 8)));
        for (std::size_t i = 0; i < count_; ++i)
            next[i] = storage_[(head_ + i) % storage_.size()];
        storage_.swap(next);
        head_ = 0;
    }

    // Precondition: reserve_additional covered this insertion and no mutation
    // consumed its capacity. This operation is internal to the serialized owner.
    void push_reserved(std::uint32_t slot) noexcept {
        assert(count_ < storage_.size());
        storage_[(head_ + count_) % storage_.size()] = slot;
        ++count_;
    }
    void push_back(std::uint32_t slot) {
        reserve_additional(1);
        push_reserved(slot);
    }
    void pop_front() noexcept {
        assert(count_ != 0);
        head_ = (head_ + 1) % storage_.size();
        if (--count_ == 0) head_ = 0;
    }
    void clear() noexcept { head_ = count_ = 0; }
};
} // namespace vj::engine::cpp
#endif

#pragma once
/**
 * @file lockfree_view.hpp
 * @brief C++20 RAII owners and read-only views for lock-free containers.
 */

#include "vj/lockfree.hpp"

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace vj {

class MpmcQueueView {
   public:
    explicit MpmcQueueView(const VjMPMCQueue* queue) noexcept : queue_(queue) {}
    [[nodiscard]] explicit operator bool() const noexcept { return queue_ != nullptr; }
    [[nodiscard]] const VjMPMCQueue* raw() const noexcept { return queue_; }
    [[nodiscard]] std::size_t capacity() const noexcept { return queue_ ? queue_->capacity : 0; }
    [[nodiscard]] std::size_t size() const noexcept {
        return queue_ ? vj_mpmc_queue_size(queue_) : 0;
    }
    [[nodiscard]] bool empty() const noexcept {
        return !queue_ || vj_mpmc_queue_is_empty(queue_);
    }

   private:
    const VjMPMCQueue* queue_;
};

class MpmcQueueGuard {
   public:
    explicit MpmcQueueGuard(std::size_t capacity) noexcept
        : initialized_(vj_mpmc_queue_init(&queue_, capacity)) {}
    ~MpmcQueueGuard() noexcept { reset(); }

    MpmcQueueGuard(const MpmcQueueGuard&) = delete;
    MpmcQueueGuard& operator=(const MpmcQueueGuard&) = delete;
    [[nodiscard]] explicit operator bool() const noexcept { return initialized_; }
    [[nodiscard]] VjMPMCQueue* raw() noexcept { return initialized_ ? &queue_ : nullptr; }
    [[nodiscard]] MpmcQueueView view() const noexcept {
        return MpmcQueueView(initialized_ ? &queue_ : nullptr);
    }
    void reset() noexcept {
        if (initialized_) {
            vj_mpmc_queue_destroy(&queue_);
            initialized_ = false;
        }
    }

   private:
    VjMPMCQueue queue_{};
    bool initialized_;
};

class LockFreeStackGuard {
   public:
    LockFreeStackGuard() noexcept : initialized_(true) { vj_lf_stack_init(&stack_); }
    ~LockFreeStackGuard() noexcept { reset(); }

    LockFreeStackGuard(const LockFreeStackGuard&) = delete;
    LockFreeStackGuard& operator=(const LockFreeStackGuard&) = delete;
    [[nodiscard]] explicit operator bool() const noexcept { return initialized_; }
    [[nodiscard]] VjLFStack* raw() noexcept { return initialized_ ? &stack_ : nullptr; }
    [[nodiscard]] std::size_t size() const noexcept {
        return initialized_ ? vj_lf_stack_size(&stack_) : 0;
    }
    void reset() noexcept {
        if (initialized_) {
            vj_lf_stack_destroy(&stack_);
            initialized_ = false;
        }
    }

   private:
    VjLFStack stack_{};
    bool initialized_;
};

class LockFreeListGuard {
   public:
    LockFreeListGuard() noexcept : initialized_(vj_lf_list_init(&list_)) {}
    ~LockFreeListGuard() noexcept { reset(); }

    LockFreeListGuard(const LockFreeListGuard&) = delete;
    LockFreeListGuard& operator=(const LockFreeListGuard&) = delete;
    [[nodiscard]] explicit operator bool() const noexcept { return initialized_; }
    [[nodiscard]] VjLFList* raw() noexcept { return initialized_ ? &list_ : nullptr; }
    [[nodiscard]] std::size_t size() const noexcept {
        return initialized_ ? vj_lf_list_size(&list_) : 0;
    }
    void reset() noexcept {
        if (initialized_) {
            vj_lf_list_destroy(&list_);
            initialized_ = false;
        }
    }

   private:
    VjLFList list_{};
    bool initialized_;
};

class ConcurrentMapGuard {
   public:
    explicit ConcurrentMapGuard(std::size_t buckets) noexcept
        : initialized_(vj_concurrent_map_init(&map_, buckets)) {}
    ~ConcurrentMapGuard() noexcept { reset(); }

    ConcurrentMapGuard(const ConcurrentMapGuard&) = delete;
    ConcurrentMapGuard& operator=(const ConcurrentMapGuard&) = delete;
    [[nodiscard]] explicit operator bool() const noexcept { return initialized_; }
    [[nodiscard]] VjConcurrentMap* raw() noexcept { return initialized_ ? &map_ : nullptr; }
    [[nodiscard]] std::size_t size() const noexcept {
        return initialized_ ? vj_concurrent_map_size(&map_) : 0;
    }
    void reset() noexcept {
        if (initialized_) {
            vj_concurrent_map_destroy(&map_);
            initialized_ = false;
        }
    }

   private:
    VjConcurrentMap map_{};
    bool initialized_;
};

class WorkStealingDequeGuard {
   public:
    explicit WorkStealingDequeGuard(std::size_t capacity) noexcept
        : initialized_(vj_ws_deque_init(&deque_, capacity)) {}
    ~WorkStealingDequeGuard() noexcept { reset(); }

    WorkStealingDequeGuard(const WorkStealingDequeGuard&) = delete;
    WorkStealingDequeGuard& operator=(const WorkStealingDequeGuard&) = delete;
    [[nodiscard]] explicit operator bool() const noexcept { return initialized_; }
    [[nodiscard]] VjWorkStealingDeque* raw() noexcept {
        return initialized_ ? &deque_ : nullptr;
    }
    [[nodiscard]] std::size_t size() const noexcept {
        return initialized_ ? vj_ws_deque_size(&deque_) : 0;
    }
    void reset() noexcept {
        if (initialized_) {
            vj_ws_deque_destroy(&deque_);
            initialized_ = false;
        }
    }

   private:
    VjWorkStealingDeque deque_{};
    bool initialized_;
};

static_assert(!std::is_copy_constructible_v<MpmcQueueGuard>);
static_assert(!std::is_copy_constructible_v<LockFreeStackGuard>);
static_assert(!std::is_copy_constructible_v<LockFreeListGuard>);
static_assert(!std::is_copy_constructible_v<ConcurrentMapGuard>);
static_assert(!std::is_copy_constructible_v<WorkStealingDequeGuard>);

}  // namespace vj

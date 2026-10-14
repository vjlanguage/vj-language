#pragma once
/**
 * @file runtime_ds_view.hpp
 * @brief C++20 views and scoped owners for runtime data structures.
 */

#include "vj/runtime_ds.hpp"

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace vj {

class SmallMapView {
   public:
    explicit SmallMapView(const SmallMap* map) noexcept : map_(map) {}
    [[nodiscard]] explicit operator bool() const noexcept { return map_ != nullptr; }
    [[nodiscard]] const SmallMap* raw() const noexcept { return map_; }
    [[nodiscard]] std::size_t count() const noexcept { return map_ ? small_map_count(map_) : 0; }
    [[nodiscard]] bool hash_backed() const noexcept { return map_ && map_->is_hash; }

   private:
    const SmallMap* map_;
};

class SmallMapGuard {
   public:
    SmallMapGuard() noexcept : initialized_(true) { small_map_init(&map_); }
    ~SmallMapGuard() noexcept { reset(); }
    SmallMapGuard(const SmallMapGuard&) = delete;
    SmallMapGuard& operator=(const SmallMapGuard&) = delete;
    [[nodiscard]] explicit operator bool() const noexcept { return initialized_; }
    [[nodiscard]] SmallMap* raw() noexcept { return initialized_ ? &map_ : nullptr; }
    [[nodiscard]] SmallMapView view() const noexcept { return SmallMapView(raw_const()); }
    void reset() noexcept {
        if (initialized_) {
            small_map_destroy(&map_);
            initialized_ = false;
        }
    }

   private:
    [[nodiscard]] const SmallMap* raw_const() const noexcept {
        return initialized_ ? &map_ : nullptr;
    }
    SmallMap map_{};
    bool initialized_;
};

class CompactArrayView {
   public:
    explicit CompactArrayView(const CompactArray* array) noexcept : array_(array) {}
    [[nodiscard]] explicit operator bool() const noexcept { return array_ != nullptr; }
    [[nodiscard]] const CompactArray* raw() const noexcept { return array_; }
    [[nodiscard]] std::size_t length() const noexcept {
        return array_ ? compact_array_length(array_) : 0;
    }
    [[nodiscard]] std::size_t capacity() const noexcept { return array_ ? array_->capacity : 0; }
    [[nodiscard]] uint64_t get(std::size_t index) const noexcept {
        return array_ ? compact_array_get(array_, index) : 0;
    }

   private:
    const CompactArray* array_;
};

class CompactArrayGuard {
   public:
    explicit CompactArrayGuard(std::size_t capacity = 0) noexcept : initialized_(true) {
        if (capacity) compact_array_init_capacity(&array_, capacity);
        else compact_array_init(&array_);
    }
    ~CompactArrayGuard() noexcept { reset(); }
    CompactArrayGuard(const CompactArrayGuard&) = delete;
    CompactArrayGuard& operator=(const CompactArrayGuard&) = delete;
    [[nodiscard]] explicit operator bool() const noexcept { return initialized_; }
    [[nodiscard]] CompactArray* raw() noexcept { return initialized_ ? &array_ : nullptr; }
    [[nodiscard]] CompactArrayView view() const noexcept {
        return CompactArrayView(initialized_ ? &array_ : nullptr);
    }
    void reset() noexcept {
        if (initialized_) {
            compact_array_destroy(&array_);
            initialized_ = false;
        }
    }

   private:
    CompactArray array_{};
    bool initialized_;
};

class RopeView {
   public:
    explicit RopeView(const RopeString* rope) noexcept : rope_(rope) {}
    [[nodiscard]] explicit operator bool() const noexcept { return rope_ != nullptr; }
    [[nodiscard]] const RopeString* raw() const noexcept { return rope_; }
    [[nodiscard]] std::size_t length() const noexcept { return rope_ ? rope_length(rope_) : 0; }

   private:
    const RopeString* rope_;
};

class RopeGuard {
   public:
    RopeGuard() noexcept : initialized_(true) { rope_init(&rope_); }
    ~RopeGuard() noexcept { reset(); }
    RopeGuard(const RopeGuard&) = delete;
    RopeGuard& operator=(const RopeGuard&) = delete;
    [[nodiscard]] explicit operator bool() const noexcept { return initialized_; }
    [[nodiscard]] RopeString* raw() noexcept { return initialized_ ? &rope_ : nullptr; }
    [[nodiscard]] RopeView view() const noexcept {
        return RopeView(initialized_ ? &rope_ : nullptr);
    }
    void reset() noexcept {
        if (initialized_) {
            rope_destroy(&rope_);
            initialized_ = false;
        }
    }

   private:
    RopeString rope_{};
    bool initialized_;
};

class BitVectorView {
   public:
    explicit BitVectorView(const RuntimeBitVector* vector) noexcept : vector_(vector) {}
    [[nodiscard]] explicit operator bool() const noexcept { return vector_ != nullptr; }
    [[nodiscard]] const RuntimeBitVector* raw() const noexcept { return vector_; }
    [[nodiscard]] std::size_t bit_count() const noexcept { return vector_ ? vector_->bit_count : 0; }
    [[nodiscard]] std::size_t popcount() const noexcept {
        return vector_ ? rt_bitvec_popcount(vector_) : 0;
    }
    [[nodiscard]] bool test(std::size_t index) const noexcept {
        return vector_ && index < vector_->bit_count && rt_bitvec_test(vector_, index);
    }

   private:
    const RuntimeBitVector* vector_;
};

class BitVectorGuard {
   public:
    explicit BitVectorGuard(std::size_t bit_count) noexcept : initialized_(true) {
        rt_bitvec_init(&vector_, bit_count);
    }
    ~BitVectorGuard() noexcept { reset(); }
    BitVectorGuard(const BitVectorGuard&) = delete;
    BitVectorGuard& operator=(const BitVectorGuard&) = delete;
    [[nodiscard]] explicit operator bool() const noexcept { return initialized_; }
    [[nodiscard]] RuntimeBitVector* raw() noexcept { return initialized_ ? &vector_ : nullptr; }
    [[nodiscard]] BitVectorView view() const noexcept {
        return BitVectorView(initialized_ ? &vector_ : nullptr);
    }
    void reset() noexcept {
        if (initialized_) {
            rt_bitvec_destroy(&vector_);
            initialized_ = false;
        }
    }

   private:
    RuntimeBitVector vector_{};
    bool initialized_;
};

class SparseSetView {
   public:
    explicit SparseSetView(const SparseSet* set) noexcept : set_(set) {}
    [[nodiscard]] explicit operator bool() const noexcept { return set_ != nullptr; }
    [[nodiscard]] const SparseSet* raw() const noexcept { return set_; }
    [[nodiscard]] std::size_t count() const noexcept { return set_ ? sparse_set_count(set_) : 0; }
    [[nodiscard]] bool contains(uint32_t value) const noexcept {
        return set_ && sparse_set_contains(set_, value);
    }

   private:
    const SparseSet* set_;
};

class SparseSetGuard {
   public:
    explicit SparseSetGuard(std::size_t max_value) noexcept : initialized_(true) {
        sparse_set_init(&set_, max_value);
    }
    ~SparseSetGuard() noexcept { reset(); }
    SparseSetGuard(const SparseSetGuard&) = delete;
    SparseSetGuard& operator=(const SparseSetGuard&) = delete;
    [[nodiscard]] explicit operator bool() const noexcept { return initialized_; }
    [[nodiscard]] SparseSet* raw() noexcept { return initialized_ ? &set_ : nullptr; }
    [[nodiscard]] SparseSetView view() const noexcept {
        return SparseSetView(initialized_ ? &set_ : nullptr);
    }
    void reset() noexcept {
        if (initialized_) {
            sparse_set_destroy(&set_);
            initialized_ = false;
        }
    }

   private:
    SparseSet set_{};
    bool initialized_;
};

class DequeView {
   public:
    explicit DequeView(const RuntimeDeque* deque) noexcept : deque_(deque) {}
    [[nodiscard]] explicit operator bool() const noexcept { return deque_ != nullptr; }
    [[nodiscard]] const RuntimeDeque* raw() const noexcept { return deque_; }
    [[nodiscard]] std::size_t count() const noexcept { return deque_ ? rt_deque_count(deque_) : 0; }
    [[nodiscard]] bool empty() const noexcept { return !deque_ || rt_deque_is_empty(deque_); }

   private:
    const RuntimeDeque* deque_;
};

class DequeGuard {
   public:
    explicit DequeGuard(std::size_t capacity = 0) noexcept : initialized_(true) {
        if (capacity) rt_deque_init_capacity(&deque_, capacity);
        else rt_deque_init(&deque_);
    }
    ~DequeGuard() noexcept { reset(); }
    DequeGuard(const DequeGuard&) = delete;
    DequeGuard& operator=(const DequeGuard&) = delete;
    [[nodiscard]] explicit operator bool() const noexcept { return initialized_; }
    [[nodiscard]] RuntimeDeque* raw() noexcept { return initialized_ ? &deque_ : nullptr; }
    [[nodiscard]] DequeView view() const noexcept {
        return DequeView(initialized_ ? &deque_ : nullptr);
    }
    void reset() noexcept {
        if (initialized_) {
            rt_deque_destroy(&deque_);
            initialized_ = false;
        }
    }

   private:
    RuntimeDeque deque_{};
    bool initialized_;
};

class RingBufferView {
   public:
    explicit RingBufferView(const RingBuffer* ring) noexcept : ring_(ring) {}
    [[nodiscard]] explicit operator bool() const noexcept { return ring_ != nullptr; }
    [[nodiscard]] const RingBuffer* raw() const noexcept { return ring_; }
    [[nodiscard]] std::size_t count() const noexcept { return ring_ ? ring_count(ring_) : 0; }
    [[nodiscard]] bool empty() const noexcept { return !ring_ || ring_is_empty(ring_); }
    [[nodiscard]] bool full() const noexcept { return ring_ && ring_is_full(ring_); }

   private:
    const RingBuffer* ring_;
};

class RingBufferGuard {
   public:
    explicit RingBufferGuard(std::size_t capacity) noexcept : initialized_(true) {
        ring_init(&ring_, capacity);
    }
    ~RingBufferGuard() noexcept { reset(); }
    RingBufferGuard(const RingBufferGuard&) = delete;
    RingBufferGuard& operator=(const RingBufferGuard&) = delete;
    [[nodiscard]] explicit operator bool() const noexcept { return initialized_; }
    [[nodiscard]] RingBuffer* raw() noexcept { return initialized_ ? &ring_ : nullptr; }
    [[nodiscard]] RingBufferView view() const noexcept {
        return RingBufferView(initialized_ ? &ring_ : nullptr);
    }
    void reset() noexcept {
        if (initialized_) {
            ring_destroy(&ring_);
            initialized_ = false;
        }
    }

   private:
    RingBuffer ring_{};
    bool initialized_;
};

class ICCachePoolView {
   public:
    explicit ICCachePoolView(const ICCachePool* pool) noexcept : pool_(pool) {}
    [[nodiscard]] explicit operator bool() const noexcept { return pool_ != nullptr; }
    [[nodiscard]] const ICCachePool* raw() const noexcept { return pool_; }
    [[nodiscard]] std::size_t count() const noexcept { return pool_ ? pool_->count : 0; }
    [[nodiscard]] std::size_t capacity() const noexcept { return pool_ ? pool_->capacity : 0; }
    [[nodiscard]] uint8_t generation() const noexcept { return pool_ ? pool_->generation : 0; }

   private:
    const ICCachePool* pool_;
};

class ICCachePoolGuard {
   public:
    explicit ICCachePoolGuard(std::size_t capacity) noexcept : initialized_(true) {
        ic_pool_init(&pool_, capacity);
    }
    ~ICCachePoolGuard() noexcept { reset(); }
    ICCachePoolGuard(const ICCachePoolGuard&) = delete;
    ICCachePoolGuard& operator=(const ICCachePoolGuard&) = delete;
    [[nodiscard]] explicit operator bool() const noexcept { return initialized_; }
    [[nodiscard]] ICCachePool* raw() noexcept { return initialized_ ? &pool_ : nullptr; }
    [[nodiscard]] ICCachePoolView view() const noexcept {
        return ICCachePoolView(initialized_ ? &pool_ : nullptr);
    }
    void reset() noexcept {
        if (initialized_) {
            ic_pool_destroy(&pool_);
            initialized_ = false;
        }
    }

   private:
    ICCachePool pool_{};
    bool initialized_;
};

static_assert(!std::is_copy_constructible_v<SmallMapGuard>);
static_assert(!std::is_copy_constructible_v<CompactArrayGuard>);
static_assert(!std::is_copy_constructible_v<RopeGuard>);
static_assert(!std::is_copy_constructible_v<BitVectorGuard>);
static_assert(!std::is_copy_constructible_v<SparseSetGuard>);
static_assert(!std::is_copy_constructible_v<DequeGuard>);
static_assert(!std::is_copy_constructible_v<RingBufferGuard>);
static_assert(!std::is_copy_constructible_v<ICCachePoolGuard>);

}  // namespace vj

#pragma once

/**
 * @file allocator_view.hpp
 * @brief C++20 ownership wrappers for native allocator handles.
 */

#include "vj/allocator.hpp"

#include <type_traits>

namespace vj {

/** Move-only owner for a FastAllocator returned by fast_alloc_create(). */
class FastAllocatorGuard final {
   public:
    explicit FastAllocatorGuard(::FastAllocator* allocator = nullptr) noexcept
        : allocator_(allocator) {}
    ~FastAllocatorGuard() noexcept { reset(); }

    FastAllocatorGuard(const FastAllocatorGuard&) = delete;
    FastAllocatorGuard& operator=(const FastAllocatorGuard&) = delete;
    FastAllocatorGuard(FastAllocatorGuard&& other) noexcept : allocator_(other.release()) {}
    FastAllocatorGuard& operator=(FastAllocatorGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] ::FastAllocator* raw() const noexcept { return allocator_; }
    [[nodiscard]] ::FastAllocator* release() noexcept {
        ::FastAllocator* result = allocator_;
        allocator_ = nullptr;
        return result;
    }

    void reset(::FastAllocator* allocator = nullptr) noexcept {
        if (allocator_) fast_alloc_destroy(allocator_);
        allocator_ = allocator;
    }

   private:
    ::FastAllocator* allocator_ = nullptr;
};

/** Move-only owner for an ObjectPool returned by pool_create(). */
class ObjectPoolGuard final {
   public:
    explicit ObjectPoolGuard(::ObjectPool* pool = nullptr) noexcept : pool_(pool) {}
    ~ObjectPoolGuard() noexcept { reset(); }

    ObjectPoolGuard(const ObjectPoolGuard&) = delete;
    ObjectPoolGuard& operator=(const ObjectPoolGuard&) = delete;
    ObjectPoolGuard(ObjectPoolGuard&& other) noexcept : pool_(other.release()) {}
    ObjectPoolGuard& operator=(ObjectPoolGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] ::ObjectPool* raw() const noexcept { return pool_; }
    [[nodiscard]] ::ObjectPool* release() noexcept {
        ::ObjectPool* result = pool_;
        pool_ = nullptr;
        return result;
    }

    void reset(::ObjectPool* pool = nullptr) noexcept {
        if (pool_) pool_destroy(pool_);
        pool_ = pool;
    }

   private:
    ::ObjectPool* pool_ = nullptr;
};

static_assert(!std::is_copy_constructible_v<FastAllocatorGuard>);
static_assert(std::is_move_constructible_v<FastAllocatorGuard>);
static_assert(!std::is_copy_constructible_v<ObjectPoolGuard>);
static_assert(std::is_move_constructible_v<ObjectPoolGuard>);

}  // namespace vj

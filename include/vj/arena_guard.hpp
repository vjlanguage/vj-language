#pragma once
/**
 * @file arena_guard.hpp
 * @brief C++20 RAII wrapper around the C Arena allocator
 *
 * ArenaGuard preserves B2-MEM-03 semantics: bump pointers from `alloc()` are
 * borrowed until `reset()` or destruction; they must not be individually freed
 * or adopted by GC APIs.
 *
 * ArenaGuard provides automatic destruction of an Arena when it
 * goes out of scope, eliminating the need for manual arena_destroy() calls.
 *
 * Usage:
 *   vj::ArenaGuard guard(64 * 1024);
 *   void* buf = arena_alloc(guard.get(), 256);
 *   // arena is destroyed automatically when guard exits scope
 *
 * Move-only semantics: ArenaGuard cannot be copied.
 */

#include "vj/arena.hpp"  // C Arena API
#include <cstddef>
#include <utility>

namespace vj {

class ArenaGuard {
   public:
    explicit ArenaGuard(size_t block_size = 64 * 1024) : arena_(arena_create(block_size)) {}

    ~ArenaGuard() {
        if (arena_) {
            arena_destroy(arena_);
            arena_ = nullptr;
        }
    }

    // Move-only
    ArenaGuard(ArenaGuard&& other) noexcept : arena_(std::exchange(other.arena_, nullptr)) {}

    ArenaGuard& operator=(ArenaGuard&& other) noexcept {
        if (this != &other) {
            if (arena_) {
                arena_destroy(arena_);
            }
            arena_ = std::exchange(other.arena_, nullptr);
        }
        return *this;
    }

    ArenaGuard(const ArenaGuard&) = delete;
    ArenaGuard& operator=(const ArenaGuard&) = delete;

    /// Access the underlying C Arena pointer
    [[nodiscard]] Arena* get() noexcept {
        return arena_;
    }
    [[nodiscard]] const Arena* get() const noexcept {
        return arena_;
    }

    /// Allocate size bytes from the arena
    [[nodiscard]] void* alloc(size_t size) {
        return arena_ ? arena_alloc(arena_, size) : nullptr;
    }

    /// Allocate and zero-initialise size bytes
    [[nodiscard]] void* alloc_zeroed(size_t size) {
        void* p = alloc(size);
        if (p) {
            __builtin_memset(p, 0, size);
        }
        return p;
    }

    /// Typed allocation helper
    template <typename T>
    [[nodiscard]] T* alloc_one() {
        return static_cast<T*>(alloc(sizeof(T)));
    }

    [[nodiscard]] void* alloc_aligned(size_t size, size_t alignment) {
        return arena_ ? arena_alloc_aligned(arena_, size, alignment) : nullptr;
    }

    /// Reset the arena (all pointers become invalid, memory is reused)
    void reset() noexcept {
        if (arena_) {
            arena_reset(arena_);
        }
    }

    /// Release ownership without destroying (caller takes responsibility)
    [[nodiscard]] Arena* release() noexcept {
        return std::exchange(arena_, nullptr);
    }

    /// Check validity
    explicit operator bool() const noexcept {
        return arena_ != nullptr;
    }

   private:
    Arena* arena_;
};

}  // namespace vj

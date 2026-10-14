#pragma once

/**
 * @file gen_gc_view.hpp
 * @brief C++20 ownership wrapper for the generational garbage collector.
 */

#include "vj/gen_gc.hpp"

#include <type_traits>

namespace vj {

/**
 * Move-only owner for a heap-allocated GenGC returned by gen_gc_create*.
 * Borrowed objects allocated by the collector remain owned by GenGC and are
 * not exposed as independently destroyable handles.
 */
class GenGcGuard final {
   public:
    explicit GenGcGuard(::GenGC* gc = nullptr) noexcept : gc_(gc) {}
    ~GenGcGuard() noexcept { reset(); }

    GenGcGuard(const GenGcGuard&) = delete;
    GenGcGuard& operator=(const GenGcGuard&) = delete;
    GenGcGuard(GenGcGuard&& other) noexcept : gc_(other.release()) {}
    GenGcGuard& operator=(GenGcGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] ::GenGC* raw() const noexcept { return gc_; }
    [[nodiscard]] ::GenGC* release() noexcept {
        ::GenGC* result = gc_;
        gc_ = nullptr;
        return result;
    }

    void reset(::GenGC* gc = nullptr) noexcept {
        if (gc_) gen_gc_destroy(gc_);
        gc_ = gc;
    }

   private:
    ::GenGC* gc_ = nullptr;
};

static_assert(!std::is_copy_constructible_v<GenGcGuard>);
static_assert(std::is_move_constructible_v<GenGcGuard>);

}  // namespace vj

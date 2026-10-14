#pragma once
/**
 * @file vector_view.hpp
 * @brief C++20 ownership and non-owning views for the generic Vector ABI.
 */

#include "vj/vector.hpp"

#include <cstddef>
#include <type_traits>
#include <utility>

namespace vj {

class VectorView {
   public:
    explicit VectorView(const Vector* vector) noexcept : vector_(vector) {}

    [[nodiscard]] explicit operator bool() const noexcept { return vector_ != nullptr; }
    [[nodiscard]] const Vector* raw() const noexcept { return vector_; }
    [[nodiscard]] std::size_t size() const noexcept { return vector_ ? vector_->size : 0; }
    [[nodiscard]] std::size_t capacity() const noexcept {
        return vector_ ? vector_->capacity : 0;
    }
    [[nodiscard]] bool empty() const noexcept { return size() == 0; }
    [[nodiscard]] void* const* data() const noexcept {
        return vector_ ? vector_->data : nullptr;
    }
    [[nodiscard]] void* get(std::size_t index) const noexcept {
        return vector_ ? vector_get(vector_, index) : nullptr;
    }

   private:
    const Vector* vector_;
};

class VectorGuard {
   public:
    explicit VectorGuard(Vector* vector = nullptr) noexcept : vector_(vector) {}
    ~VectorGuard() noexcept { reset(); }

    VectorGuard(const VectorGuard&) = delete;
    VectorGuard& operator=(const VectorGuard&) = delete;
    VectorGuard(VectorGuard&& other) noexcept : vector_(other.release()) {}
    VectorGuard& operator=(VectorGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] static VectorGuard create() noexcept { return VectorGuard(vector_create()); }
    [[nodiscard]] explicit operator bool() const noexcept { return vector_ != nullptr; }
    [[nodiscard]] Vector* raw() const noexcept { return vector_; }
    [[nodiscard]] VectorView view() const noexcept { return VectorView(vector_); }
    [[nodiscard]] Vector* release() noexcept {
        Vector* result = vector_;
        vector_ = nullptr;
        return result;
    }
    void reset(Vector* vector = nullptr) noexcept {
        if (vector_) vector_destroy(vector_);
        vector_ = vector;
    }

    void push(void* item) noexcept {
        if (vector_) vector_push(vector_, item);
    }
    [[nodiscard]] void* pop() noexcept { return vector_ ? vector_pop(vector_) : nullptr; }
    void clear() noexcept {
        if (vector_) vector_clear(vector_);
    }

   private:
    Vector* vector_;
};

static_assert(!std::is_copy_constructible_v<VectorGuard>);
static_assert(std::is_move_constructible_v<VectorGuard>);

}  // namespace vj

#pragma once

/**
 * @file shape_view.hpp
 * @brief C++20 ownership wrappers for shape runtime handles.
 */

#include "vj/shape.hpp"

#include <type_traits>

namespace vj {

/**
 * Move-only owner for a shape registry. All Shape* values produced by the
 * registry are borrowed and are released together with the registry.
 */
class ShapeRegistryGuard final {
   public:
    explicit ShapeRegistryGuard(::ShapeRegistry* registry = nullptr) noexcept
        : registry_(registry) {}
    ~ShapeRegistryGuard() noexcept { reset(); }

    ShapeRegistryGuard(const ShapeRegistryGuard&) = delete;
    ShapeRegistryGuard& operator=(const ShapeRegistryGuard&) = delete;
    ShapeRegistryGuard(ShapeRegistryGuard&& other) noexcept : registry_(other.release()) {}
    ShapeRegistryGuard& operator=(ShapeRegistryGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] ::ShapeRegistry* raw() const noexcept { return registry_; }
    [[nodiscard]] ::ShapeRegistry* release() noexcept {
        ::ShapeRegistry* result = registry_;
        registry_ = nullptr;
        return result;
    }

    void reset(::ShapeRegistry* registry = nullptr) noexcept {
        if (registry_) shape_registry_destroy(registry_);
        registry_ = registry;
    }

   private:
    ::ShapeRegistry* registry_ = nullptr;
};

/** Move-only owner for an independently allocated shaped object. */
class ShapedObjectGuard final {
   public:
    explicit ShapedObjectGuard(::ShapedObject* object = nullptr) noexcept : object_(object) {}
    ~ShapedObjectGuard() noexcept { reset(); }

    ShapedObjectGuard(const ShapedObjectGuard&) = delete;
    ShapedObjectGuard& operator=(const ShapedObjectGuard&) = delete;
    ShapedObjectGuard(ShapedObjectGuard&& other) noexcept : object_(other.release()) {}
    ShapedObjectGuard& operator=(ShapedObjectGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] ::ShapedObject* raw() const noexcept { return object_; }
    [[nodiscard]] ::ShapedObject* release() noexcept {
        ::ShapedObject* result = object_;
        object_ = nullptr;
        return result;
    }

    void reset(::ShapedObject* object = nullptr) noexcept {
        if (object_) shaped_object_destroy(object_);
        object_ = object;
    }

   private:
    ::ShapedObject* object_ = nullptr;
};

static_assert(!std::is_copy_constructible_v<ShapeRegistryGuard>);
static_assert(std::is_move_constructible_v<ShapeRegistryGuard>);
static_assert(!std::is_copy_constructible_v<ShapedObjectGuard>);
static_assert(std::is_move_constructible_v<ShapedObjectGuard>);

}  // namespace vj

#pragma once

/**
 * @file collections_view.hpp
 * @brief C++20 views and ownership contracts for list/set/map collections.
 */

#include "vj/collections.hpp"

#include <cstddef>
#include <type_traits>
#include <utility>

namespace vj {

template <typename T, void (*Destroy)(T*)>
class CollectionHandleGuard {
   public:
    explicit CollectionHandleGuard(T* handle = nullptr) noexcept : handle_(handle) {}
    ~CollectionHandleGuard() noexcept { reset(); }

    CollectionHandleGuard(const CollectionHandleGuard&) = delete;
    CollectionHandleGuard& operator=(const CollectionHandleGuard&) = delete;
    CollectionHandleGuard(CollectionHandleGuard&& other) noexcept : handle_(other.release()) {}

    CollectionHandleGuard& operator=(CollectionHandleGuard&& other) noexcept {
        if (this != &other) {
            reset();
            handle_ = other.release();
        }
        return *this;
    }

    [[nodiscard]] explicit operator bool() const noexcept { return handle_ != nullptr; }
    [[nodiscard]] T* get() const noexcept { return handle_; }
    [[nodiscard]] T* release() noexcept { return std::exchange(handle_, nullptr); }

    void reset(T* handle = nullptr) noexcept {
        if (handle_ != nullptr) {
            Destroy(handle_);
        }
        handle_ = handle;
    }

   private:
    T* handle_;
};

class ListView {
   public:
    explicit ListView(const VjList* list) noexcept : list_(list) {}
    [[nodiscard]] explicit operator bool() const noexcept { return list_ != nullptr; }
    [[nodiscard]] const VjList* get() const noexcept { return list_; }
    [[nodiscard]] std::size_t count() const noexcept { return list_ ? list_->count : 0; }
    [[nodiscard]] bool empty() const noexcept { return !list_ || vj_list_is_empty(list_); }
    [[nodiscard]] VjValue get_value(int64_t index) const noexcept {
        return list_ ? vj_list_get(list_, index) : vj_null_value();
    }

   private:
    const VjList* list_;
};

class SetView {
   public:
    explicit SetView(const VjSet* set) noexcept : set_(set) {}
    [[nodiscard]] explicit operator bool() const noexcept { return set_ != nullptr; }
    [[nodiscard]] const VjSet* get() const noexcept { return set_; }
    [[nodiscard]] std::size_t count() const noexcept { return set_ ? set_->count : 0; }
    [[nodiscard]] bool empty() const noexcept { return !set_ || vj_set_is_empty(set_); }
    [[nodiscard]] bool contains(VjValue value) const noexcept {
        return set_ && vj_set_contains(set_, value);
    }

   private:
    const VjSet* set_;
};

class MapView {
   public:
    explicit MapView(const VjMap* map) noexcept : map_(map) {}
    [[nodiscard]] explicit operator bool() const noexcept { return map_ != nullptr; }
    [[nodiscard]] const VjMap* get() const noexcept { return map_; }
    [[nodiscard]] std::size_t count() const noexcept { return map_ ? map_->count : 0; }
    [[nodiscard]] bool empty() const noexcept { return !map_ || vj_map_is_empty(map_); }
    [[nodiscard]] bool has(VjValue key) const noexcept { return map_ && vj_map_has(map_, key); }
    [[nodiscard]] VjValue get_value(VjValue key, bool* found = nullptr) const noexcept {
        return map_ ? vj_map_get(map_, key, found) : vj_null_value();
    }

   private:
    const VjMap* map_;
};

using ListGuard = CollectionHandleGuard<VjList, &vj_list_free>;
using SetGuard = CollectionHandleGuard<VjSet, &vj_set_free>;
using MapGuard = CollectionHandleGuard<VjMap, &vj_map_free>;

static_assert(!std::is_copy_constructible_v<ListGuard>);
static_assert(std::is_move_constructible_v<ListGuard>);
static_assert(!std::is_copy_constructible_v<SetGuard>);
static_assert(!std::is_copy_constructible_v<MapGuard>);
static_assert(std::is_trivially_copyable_v<ListView>);
static_assert(std::is_trivially_copyable_v<SetView>);
static_assert(std::is_trivially_copyable_v<MapView>);

}  // namespace vj

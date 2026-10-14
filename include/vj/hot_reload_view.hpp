#pragma once

/**
 * @file hot_reload_view.hpp
 * @brief C++20 ownership wrappers for hot-reload runtime handles.
 */

#include "vj/hot_reload.hpp"

#include <type_traits>

namespace vj {

template <typename Handle, void (*Destroy)(Handle*)>
class HotReloadHandleGuard final {
   public:
    explicit HotReloadHandleGuard(Handle* handle = nullptr) noexcept : handle_(handle) {}
    ~HotReloadHandleGuard() noexcept { reset(); }

    HotReloadHandleGuard(const HotReloadHandleGuard&) = delete;
    HotReloadHandleGuard& operator=(const HotReloadHandleGuard&) = delete;
    HotReloadHandleGuard(HotReloadHandleGuard&& other) noexcept : handle_(other.release()) {}
    HotReloadHandleGuard& operator=(HotReloadHandleGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] Handle* raw() const noexcept { return handle_; }
    [[nodiscard]] Handle* release() noexcept {
        Handle* result = handle_;
        handle_ = nullptr;
        return result;
    }

    void reset(Handle* handle = nullptr) noexcept {
        if (handle_) Destroy(handle_);
        handle_ = handle;
    }

   private:
    Handle* handle_ = nullptr;
};

using FileWatcherGuard =
    HotReloadHandleGuard<::VjFileWatcher, &vj_file_watcher_destroy>;
using HotReloadGuard = HotReloadHandleGuard<::VjHotReload, &vj_hot_reload_destroy>;

static_assert(!std::is_copy_constructible_v<FileWatcherGuard>);
static_assert(std::is_move_constructible_v<FileWatcherGuard>);
static_assert(!std::is_copy_constructible_v<HotReloadGuard>);
static_assert(std::is_move_constructible_v<HotReloadGuard>);

}  // namespace vj

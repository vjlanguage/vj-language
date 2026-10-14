#pragma once

/**
 * @file wasm_view.hpp
 * @brief C++20 ownership guards for the WebAssembly backend ABI.
 */

#include "vj/wasm.hpp"

#include <type_traits>
#include <utility>

namespace vj {

template <typename T, void (*Destroy)(T*)>
class WasmHandleGuard {
public:
    explicit WasmHandleGuard(T* handle = nullptr) noexcept : handle_(handle) {}
    ~WasmHandleGuard() noexcept { reset(); }

    WasmHandleGuard(const WasmHandleGuard&) = delete;
    WasmHandleGuard& operator=(const WasmHandleGuard&) = delete;

    WasmHandleGuard(WasmHandleGuard&& other) noexcept : handle_(other.release()) {}

    WasmHandleGuard& operator=(WasmHandleGuard&& other) noexcept {
        if (this != &other) {
            reset();
            handle_ = other.release();
        }
        return *this;
    }

    [[nodiscard]] T* get() const noexcept { return handle_; }
    [[nodiscard]] T* release() noexcept { return std::exchange(handle_, nullptr); }

    void reset(T* handle = nullptr) noexcept {
        if (handle_) {
            Destroy(handle_);
        }
        handle_ = handle;
    }

private:
    T* handle_ = nullptr;
};

using WasmBackendGuard = WasmHandleGuard<WasmBackend, &wasm_backend_destroy>;
using WasmModuleGuard = WasmHandleGuard<WasmModule, &wasm_module_destroy>;

static_assert(!std::is_copy_constructible_v<WasmBackendGuard>);
static_assert(std::is_move_constructible_v<WasmBackendGuard>);
static_assert(!std::is_copy_constructible_v<WasmModuleGuard>);
static_assert(std::is_move_constructible_v<WasmModuleGuard>);

}  // namespace vj

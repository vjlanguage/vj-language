#pragma once

/**
 * @file bytecode_view.hpp
 * @brief C++20 ownership wrappers for bytecode/backend buffer handles.
 */

#include "vj/backend.hpp"
#include "vj/bytecode.hpp"

#include <type_traits>

namespace vj {

template <typename Handle, void (*Destroy)(Handle*)>
class BytecodeHandleGuard final {
   public:
    explicit BytecodeHandleGuard(Handle* handle = nullptr) noexcept : handle_(handle) {}
    ~BytecodeHandleGuard() noexcept { reset(); }

    BytecodeHandleGuard(const BytecodeHandleGuard&) = delete;
    BytecodeHandleGuard& operator=(const BytecodeHandleGuard&) = delete;
    BytecodeHandleGuard(BytecodeHandleGuard&& other) noexcept : handle_(other.release()) {}
    BytecodeHandleGuard& operator=(BytecodeHandleGuard&& other) noexcept {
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

using BytecodeModuleGuard = BytecodeHandleGuard<::BCModule, &bc_module_destroy>;
using CodeBufferGuard = BytecodeHandleGuard<::CodeBuffer, &code_buffer_destroy>;
using BackendOutputGuard =
    BytecodeHandleGuard<::BackendOutput, &backend_output_destroy>;

static_assert(!std::is_copy_constructible_v<BytecodeModuleGuard>);
static_assert(std::is_move_constructible_v<BytecodeModuleGuard>);
static_assert(!std::is_copy_constructible_v<CodeBufferGuard>);
static_assert(!std::is_copy_constructible_v<BackendOutputGuard>);

}  // namespace vj

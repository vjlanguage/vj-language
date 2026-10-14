#pragma once
/** @file ffi_view.hpp @brief C++20 ownership wrapper for FFI contexts. */

#include "vj/ffi.hpp"
#include "vj/runtime/ownership.hpp"

#include <string_view>
#include <type_traits>
#include <utility>

namespace vj {

enum class FfiResultCode : int {
    Ok = FFI_OK,
    LibraryNotFound = FFI_ERROR_LIBRARY_NOT_FOUND,
    LibraryLoad = FFI_ERROR_LIBRARY_LOAD,
    SymbolNotFound = FFI_ERROR_SYMBOL_NOT_FOUND,
    TypeMismatch = FFI_ERROR_TYPE_MISMATCH,
    InvalidSignature = FFI_ERROR_INVALID_SIGNATURE,
    NullPointer = FFI_ERROR_NULL_POINTER,
    CallbackFailed = FFI_ERROR_CALLBACK_FAILED,
    OutOfMemory = FFI_ERROR_OUT_OF_MEMORY,
    NotSupported = FFI_ERROR_NOT_SUPPORTED,
    InvalidArgument = FFI_ERROR_INVALID_ARGUMENT,
};

/** Typed, non-owning view over an FFI operation status. */
class FfiResultView final {
   public:
    explicit constexpr FfiResultView(FFIResult result) noexcept
        : code_(static_cast<FfiResultCode>(result)) {}

    [[nodiscard]] constexpr FfiResultCode code() const noexcept { return code_; }
    [[nodiscard]] constexpr bool success() const noexcept {
        return code_ == FfiResultCode::Ok;
    }
    [[nodiscard]] std::string_view message() const noexcept {
        const char* text = ffi_result_message(static_cast<FFIResult>(code_));
        return text ? std::string_view(text) : std::string_view{};
    }

   private:
    FfiResultCode code_;
};

/** Move-only owner for an FFI context created by ffi_context_create(). */
class FfiContextGuard final {
   public:
    explicit FfiContextGuard(FFIContext* context = nullptr) noexcept : context_(context) {}
    ~FfiContextGuard() noexcept { reset(); }

    FfiContextGuard(const FfiContextGuard&) = delete;
    FfiContextGuard& operator=(const FfiContextGuard&) = delete;
    FfiContextGuard(FfiContextGuard&& other) noexcept : context_(other.release()) {}
    FfiContextGuard& operator=(FfiContextGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] explicit operator bool() const noexcept { return context_ != nullptr; }
    [[nodiscard]] FFIContext* raw() const noexcept { return context_; }
    [[nodiscard]] FFIContext* release() noexcept { return std::exchange(context_, nullptr); }

    void reset(FFIContext* context = nullptr) noexcept {
        if (context_) ffi_context_destroy(context_);
        context_ = context;
    }

   private:
    FFIContext* context_;
};

static_assert(runtime::ownership::FfiBoundaryOwnership::context ==
              runtime::ownership::HandleTransfer::MoveOnly);
static_assert(runtime::ownership::FfiBoundaryOwnership::registered_descriptor ==
              runtime::ownership::HandleTransfer::MoveOnly);
static_assert(runtime::ownership::FfiBoundaryOwnership::foreign_vj_value ==
              runtime::ownership::HandleTransfer::BorrowedView);
static_assert(runtime::ownership::FfiBoundaryOwnership::function_signature ==
              runtime::ownership::HandleTransfer::BorrowedView);

static_assert(!std::is_copy_constructible_v<FfiContextGuard>);
static_assert(std::is_move_constructible_v<FfiContextGuard>);
static_assert(std::is_trivially_copyable_v<FfiResultView>);

}  // namespace vj

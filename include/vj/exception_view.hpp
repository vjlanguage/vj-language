#pragma once

/**
 * @file exception_view.hpp
 * @brief C++20 typed exception view and ownership wrapper.
 */

#include "vj/exceptions.hpp"

#include <string_view>
#include <type_traits>

namespace vj {

enum class ExceptionType : int {
    None = VJ_EXCEPTION_NONE,
    Error = VJ_EXCEPTION_ERROR,
    TypeError = VJ_EXCEPTION_TYPE_ERROR,
    ValueError = VJ_EXCEPTION_VALUE_ERROR,
    IndexError = VJ_EXCEPTION_INDEX_ERROR,
    KeyError = VJ_EXCEPTION_KEY_ERROR,
    NameError = VJ_EXCEPTION_NAME_ERROR,
    AttributeError = VJ_EXCEPTION_ATTRIBUTE_ERROR,
    RuntimeError = VJ_EXCEPTION_RUNTIME_ERROR,
    MemoryError = VJ_EXCEPTION_MEMORY_ERROR,
    IoError = VJ_EXCEPTION_IO_ERROR,
    AssertionError = VJ_EXCEPTION_ASSERTION_ERROR,
    ImportError = VJ_EXCEPTION_IMPORT_ERROR,
    SyntaxError = VJ_EXCEPTION_SYNTAX_ERROR,
    User = VJ_EXCEPTION_USER,
    Count = VJ_EXCEPTION_COUNT,
    Invalid = VJ_EXCEPTION_INVALID,
};

class ExceptionView final {
   public:
    explicit ExceptionView(const ::VjException* exception) noexcept : exception_(exception) {}

    [[nodiscard]] explicit operator bool() const noexcept { return exception_ != nullptr; }
    [[nodiscard]] ExceptionType type() const noexcept {
        return exception_ ? static_cast<ExceptionType>(exception_->type) : ExceptionType::None;
    }
    [[nodiscard]] std::string_view message() const noexcept {
        return exception_ && exception_->message ? std::string_view(exception_->message)
                                                 : std::string_view{};
    }
    [[nodiscard]] std::size_t frame_count() const noexcept {
        return exception_ ? exception_->frame_count : 0;
    }
    [[nodiscard]] ExceptionView cause() const noexcept {
        return ExceptionView(exception_ ? exception_->cause : nullptr);
    }
    [[nodiscard]] const ::VjException* raw() const noexcept { return exception_; }

   private:
    const ::VjException* exception_;
};

class ExceptionGuard final {
   public:
    explicit ExceptionGuard(::VjException* exception = nullptr) noexcept : exception_(exception) {}
    ~ExceptionGuard() noexcept { reset(); }

    ExceptionGuard(const ExceptionGuard&) = delete;
    ExceptionGuard& operator=(const ExceptionGuard&) = delete;
    ExceptionGuard(ExceptionGuard&& other) noexcept : exception_(other.release()) {}
    ExceptionGuard& operator=(ExceptionGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] ::VjException* raw() const noexcept { return exception_; }
    [[nodiscard]] ExceptionView view() const noexcept { return ExceptionView(exception_); }
    [[nodiscard]] ::VjException* release() noexcept {
        ::VjException* result = exception_;
        exception_ = nullptr;
        return result;
    }
    void reset(::VjException* exception = nullptr) noexcept {
        if (exception_) vj_exception_free(exception_);
        exception_ = exception;
    }

   private:
    ::VjException* exception_ = nullptr;
};

static_assert(std::is_trivially_copyable_v<ExceptionView>);
static_assert(!std::is_copy_constructible_v<ExceptionGuard>);
static_assert(std::is_move_constructible_v<ExceptionGuard>);

}  // namespace vj

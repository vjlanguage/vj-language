#pragma once

/**
 * @file comptime_eval_view.hpp
 * @brief C++20 typed, non-owning view for compile-time values.
 */

#include "vj/comptime_eval.hpp"

#include <cstdint>
#include <string_view>
#include <type_traits>

namespace vj {

enum class ComptimeValueKindView : int {
    Integer = COMPTIME_INT,
    Float = COMPTIME_FLOAT,
    Boolean = COMPTIME_BOOL,
    String = COMPTIME_STRING,
    Null = COMPTIME_NULL,
    Array = COMPTIME_ARRAY,
    Tuple = COMPTIME_TUPLE,
    Object = COMPTIME_OBJECT,
    Function = COMPTIME_FUNCTION,
    Error = COMPTIME_ERROR,
};

class ComptimeValueView {
   public:
    explicit ComptimeValueView(const ComptimeValue* value) noexcept : value_(value) {}

    [[nodiscard]] explicit operator bool() const noexcept { return value_ != nullptr; }
    [[nodiscard]] ComptimeValueKindView kind() const noexcept {
        return value_ ? static_cast<ComptimeValueKindView>(value_->kind)
                      : ComptimeValueKindView::Null;
    }
    [[nodiscard]] std::int64_t int_value() const noexcept {
        return value_ && value_->kind == COMPTIME_INT ? value_->as.int_val : 0;
    }
    [[nodiscard]] double float_value() const noexcept {
        return value_ && value_->kind == COMPTIME_FLOAT ? value_->as.float_val : 0.0;
    }
    [[nodiscard]] bool bool_value() const noexcept {
        return value_ && value_->kind == COMPTIME_BOOL && value_->as.bool_val;
    }
    [[nodiscard]] std::string_view string_value() const noexcept {
        return value_ && value_->kind == COMPTIME_STRING
                   ? std::string_view(value_->as.string_val.data, value_->as.string_val.length)
                   : std::string_view{};
    }
    [[nodiscard]] std::string_view error_message() const noexcept {
        return value_ && value_->kind == COMPTIME_ERROR && value_->as.error.message
                   ? std::string_view(value_->as.error.message)
                   : std::string_view{};
    }
    [[nodiscard]] const ComptimeValue* raw() const noexcept { return value_; }

   private:
    const ComptimeValue* value_;
};

static_assert(std::is_trivially_copyable_v<ComptimeValueView>);

}  // namespace vj

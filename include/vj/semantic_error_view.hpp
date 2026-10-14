#pragma once

/**
 * @file semantic_error_view.hpp
 * @brief C++20 typed, non-owning view for semantic diagnostics.
 */

#include "vj/semantic_error.hpp"

#include <string_view>
#include <type_traits>

namespace vj {

enum class SemanticErrorSeverity : int {
    Hint = SEMANTIC_SEVERITY_HINT,
    Info = SEMANTIC_SEVERITY_INFO,
    Warning = SEMANTIC_SEVERITY_WARNING,
    Error = SEMANTIC_SEVERITY_ERROR,
    Fatal = SEMANTIC_SEVERITY_FATAL,
};

enum class SemanticErrorCategory : int {
    Type = SEMANTIC_CAT_TYPE,
    Name = SEMANTIC_CAT_NAME,
    Scope = SEMANTIC_CAT_SCOPE,
    ControlFlow = SEMANTIC_CAT_CONTROL_FLOW,
    Declaration = SEMANTIC_CAT_DECLARATION,
    Usage = SEMANTIC_CAT_USAGE,
    Style = SEMANTIC_CAT_STYLE,
};

class SemanticErrorView {
   public:
    explicit SemanticErrorView(const SemanticError* error) noexcept : error_(error) {}

    [[nodiscard]] explicit operator bool() const noexcept { return error_ != nullptr; }
    [[nodiscard]] SemanticErrorSeverity severity() const noexcept {
        return error_ ? static_cast<SemanticErrorSeverity>(error_->severity)
                      : SemanticErrorSeverity::Hint;
    }
    [[nodiscard]] SemanticErrorCategory category() const noexcept {
        return error_ ? static_cast<SemanticErrorCategory>(error_->category)
                      : SemanticErrorCategory::Type;
    }
    [[nodiscard]] SemanticErrorCode code() const noexcept {
        return error_ ? error_->code : static_cast<SemanticErrorCode>(0);
    }
    [[nodiscard]] std::string_view message() const noexcept {
        return error_ && error_->message ? std::string_view(error_->message)
                                         : std::string_view{};
    }
    [[nodiscard]] std::string_view source_line() const noexcept {
        return error_ && error_->source_line ? std::string_view(error_->source_line)
                                             : std::string_view{};
    }
    [[nodiscard]] std::string_view identifier() const noexcept {
        return error_ && error_->identifier
                   ? std::string_view(error_->identifier, error_->identifier_len)
                   : std::string_view{};
    }
    [[nodiscard]] const SemanticError* raw() const noexcept { return error_; }

   private:
    const SemanticError* error_;
};

static_assert(std::is_trivially_copyable_v<SemanticErrorView>);

}  // namespace vj

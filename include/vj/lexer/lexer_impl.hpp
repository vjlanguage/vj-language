#pragma once
/**
 * @file include/vj/lexer/lexer_impl.hpp
 * @brief Impl-layer declarations for the C++20 lexer module.
 *
 * Exposes free functions in `vj::lexer` that are called by
 * `src/lexer/lexer_interop.cpp` to provide `extern "C"` wrappers.
 * Never include this header from pure C code.
 */

#include "vj/lexer/lexer.hpp"
#include <string_view>

namespace vj::lexer {

/// Keyword lookup — delegates to Lexer::keyword_lookup (static method).
/// Exposed here so lexer_interop.cpp can call it without instantiating a Lexer.
[[nodiscard]] TokenType keyword_lookup_impl(std::string_view text) noexcept;

}  // namespace vj::lexer

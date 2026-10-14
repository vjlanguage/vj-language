#pragma once
/**
 * @file include/vj/lexer/token.hpp
 * @brief C++20 implementation-layer declarations for token utilities.
 *
 * These `_impl` functions are the authoritative C++ implementations.
 * The `extern "C"` wrappers in `src/lexer/token_interop.cpp` forward
 * the legacy C ABI (`token_type_to_string`, `token_should_insert_semicolon`)
 * to these functions.
 *
 * All functions are `noexcept` and return types that require no allocation.
 */

#include "vj/lexer/lexer.hpp"  // TokenType

namespace vj::lexer {

enum class OperatorOverloadArity : unsigned char {
    Invalid = 0,
    Unary = 1,
    Binary = 2,
    UnaryOrBinary = 3,
};

/**
 * @brief Return a human-readable name for a token type.
 *
 * Returns a `std::string_view` into a statically-allocated table.
 * The view is always valid for the process lifetime.
 *
 * Corresponds to the C function `token_type_to_string(VJTokenType)`.
 */
[[nodiscard]] std::string_view token_type_name_impl(TokenType t) noexcept;

/**
 * @brief Return true if a newline after this token should be treated as a
 *        virtual semicolon (automatic semicolon insertion rule).
 *
 * Corresponds to the C function `token_should_insert_semicolon(VJTokenType)`.
 */
[[nodiscard]] bool token_should_insert_semicolon_impl(TokenType t) noexcept;

/**
 * @brief Return true if the token type is a language keyword.
 *
 * Covers TOKEN_KW_* tokens only (preprocessor directives are not keywords).
 */
[[nodiscard]] bool token_is_keyword_impl(TokenType t) noexcept;

/** Return the valid arities for a language operator declaration. */
[[nodiscard]] OperatorOverloadArity token_operator_overload_arity_impl(
    TokenType t) noexcept;

/** Return whether a token can name an overloaded operator. */
[[nodiscard]] bool token_is_overloadable_operator_impl(TokenType t) noexcept;

/** Return whether an operator overload must return bool. */
[[nodiscard]] bool token_operator_overload_requires_bool_result_impl(
    TokenType t) noexcept;

}  // namespace vj::lexer

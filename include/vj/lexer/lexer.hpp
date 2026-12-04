#pragma once
/**
 * @file include/vj/lexer/lexer.hpp
 * @brief C++20 type declarations for the VJ lexer module.
 *
 * Defines `vj::lexer::TokenType` (enum class), `vj::lexer::Token` (struct),
 * and the `vj::lexer::Lexer` class declaration.
 *
 * **Value compatibility guarantee**: `TokenType` underlying type is `int`
 * and each enumerator has the same ordinal value as the corresponding
 * `VJTokenType` value in `include/vj/token.hpp`.  Conversion is zero-overhead:
 *
 *   VJTokenType c_val  = TOKEN_KW_IF;   // == 0
 *   TokenType   cpp_val = from_c_token_type(c_val); // == TokenType::KW_IF == 0
 *
 * Never assign explicit values here — rely on sequential assignment and keep
 * the order 100 % in sync with `VJTokenType` in token.hpp.
 */

#include <string_view>
#include <cstdint>
#include "vj/lexer/token_type.hpp"

namespace vj::lexer {

// ---------------------------------------------------------------------------
// Token — zero-copy; `value` is a string_view into the original source buffer
// ---------------------------------------------------------------------------
struct Token {
    TokenType type = TokenType::ERROR;
    std::string_view value;  ///< points into caller-owned source buffer
    uint32_t line = 0;       ///< 1-based line number
    uint32_t column = 0;     ///< 1-based column number
    uint32_t offset = 0;     ///< byte offset from start of source
};

// ---------------------------------------------------------------------------
// Lexer — implemented in src/lexer/lexer.cpp (Day 13)
//
// Field order is IDENTICAL to the C `::Lexer` struct in `include/vj/lexer.hpp`
// so that `reinterpret_cast<vj::lexer::Lexer*>(c_ptr)` is valid in the
// lexer_interop layer.  Do NOT reorder or insert fields.
// ---------------------------------------------------------------------------
class Lexer {
   public:
    explicit Lexer(const char* source) noexcept;

    [[nodiscard]] Token next_token() noexcept;
    [[nodiscard]] Token continue_string() noexcept;
    [[nodiscard]] bool in_interpolation() const noexcept;
    [[nodiscard]] bool is_at_end() const noexcept;
    [[nodiscard]] bool had_error() const noexcept;

    /// Keyword lookup (also used by lexer_interop.cpp)
    static TokenType keyword_lookup(std::string_view text) noexcept;

   private:
    // ── Fields: same order/types as ::Lexer (see include/vj/lexer.hpp) ──────
    const char* source_ = nullptr;
    const char* start_ = nullptr;
    const char* current_ = nullptr;
    std::size_t line_ = 1;
    std::size_t column_ = 1;
    TokenType last_type_ = TokenType::EOF_;
    bool had_error_ = false;
    int interp_depth_ = 0;
    char interp_quote_ = '\0';
    int interp_brace_depth_ = 0;
    bool at_line_start_ = true;
    bool layout_pending_ = false;
    int layout_depth_ = 0;
    int pending_dedents_ = 0;
    int indent_stack_[32] = {0};
    bool synthetic_indent_[32] = {false};
    int line_indent_ = 0;
    int layout_header_indent_ = 0;
    bool workflow_header_candidate_ = false;
    char interp_saved_quotes_[512] = {0};
    int interp_saved_braces_[512] = {0};

    // ── Private scanning helpers ──────────────────────────────────────────
    [[nodiscard]] char peek() const noexcept;
    [[nodiscard]] char peek_next() const noexcept;
    char advance() noexcept;
    bool match(char expected) noexcept;
    void skip_whitespace() noexcept;
    [[nodiscard]] Token scan_line_start() noexcept;
    [[nodiscard]] Token make_layout_token(TokenType type) noexcept;

    [[nodiscard]] Token make_token(TokenType type) noexcept;
    [[nodiscard]] Token error_token(const char* msg) noexcept;
    [[nodiscard]] Token scan_string(char quote) noexcept;
    [[nodiscard]] Token scan_string_continuation() noexcept;
    [[nodiscard]] Token scan_number() noexcept;
    [[nodiscard]] Token scan_identifier() noexcept;
    [[nodiscard]] Token scan_preprocessor() noexcept;
    void scan_line_comment() noexcept;
    bool scan_block_comment() noexcept;
};

}  // namespace vj::lexer

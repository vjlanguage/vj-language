#pragma once
/**
 * @file lexer_wrapper.hpp
 * @brief C++20 RAII wrapper around the VJ lexer (Phase 4 migration)
 *
 * Provides a safe, owning interface to the C Lexer.  Source text is held via
 * std::string_view so no copies are made; the caller must keep the source
 * alive for the wrapper's lifetime.
 *
 * Usage:
 * @code
 * using namespace vj;
 * std::string src = "let x = 42;";
 * LexerWrapper lx(src);
 * for (;;) {
 *     Token tok = lx.next_token();
 *     if (tok.type == TOKEN_EOF) break;
 *     // use tok ...
 * }
 * @endcode
 */

#include "vj/lexer.hpp"
#include "vj/token.hpp"
#include <cstddef>
#include <string_view>
#include <cassert>
#include <vector>

namespace vj {

/**
 * @brief RAII wrapper around the C `Lexer` struct.
 *
 * - Non-copyable (lexer has pointer-into-source semantics).
 * - Move-constructible.
 * - Provides typed `next_token()` and `tokenize()` helpers.
 */
class LexerWrapper {
   public:
    /**
     * @brief Construct and initialise the lexer for the given source view.
     * @param source  Source text.  MUST outlive this LexerWrapper.
     */
    explicit LexerWrapper(std::string_view source) noexcept : source_(source) {
        lexer_init(&lexer_, source_.data());
    }

    // Non-copyable (the C struct holds raw pointers into source_).
    LexerWrapper(const LexerWrapper&) = delete;
    LexerWrapper& operator=(const LexerWrapper&) = delete;

    // Move-constructible: reset source pointers of the moved-from object.
    LexerWrapper(LexerWrapper&& other) noexcept : source_(other.source_), lexer_(other.lexer_) {
        other.source_ = {};
        lexer_init(&other.lexer_, "");  // moved-from object left in valid state
    }
    LexerWrapper& operator=(LexerWrapper&&) = delete;

    ~LexerWrapper() = default;

    // -----------------------------------------------------------------------
    // Core interface
    // -----------------------------------------------------------------------

    /** Advance and return the next token. */
    [[nodiscard]] Token next_token() noexcept {
        return lexer_next_token(&lexer_);
    }

    /** Continue scanning after a string-interpolation segment. */
    [[nodiscard]] Token continue_string() noexcept {
        return lexer_continue_string(&lexer_);
    }

    /** @return true if the lexer is currently inside a `${}` expression. */
    [[nodiscard]] bool in_interpolation() const noexcept {
        return lexer_in_interpolation(&lexer_);
    }

    /** @return true when all source text has been consumed. */
    [[nodiscard]] bool at_end() const noexcept {
        return lexer_is_at_end(&lexer_);
    }

    /** @return true if a lexical error was encountered. */
    [[nodiscard]] bool had_error() const noexcept {
        return lexer_.had_error;
    }

    /** @return Current line number (1-based). */
    [[nodiscard]] std::size_t line() const noexcept {
        return lexer_.line;
    }

    /** @return Current column number (1-based). */
    [[nodiscard]] std::size_t column() const noexcept {
        return lexer_.column;
    }

    /** @return The source text this wrapper was constructed with. */
    [[nodiscard]] std::string_view source() const noexcept {
        return source_;
    }

    /**
     * @brief Tokenize the entire source into a vector.
     *
     * Resets the lexer to the start of the source before scanning.
     * TOKEN_EOF is included as the final element.
     *
     * @return All tokens (including EOF).
     */
    [[nodiscard]] std::vector<Token> tokenize() {
        // Re-init so repeated calls start from beginning.
        lexer_init(&lexer_, source_.data());

        std::vector<Token> tokens;
        tokens.reserve(64);
        for (;;) {
            Token const tok = lexer_next_token(&lexer_);
            tokens.push_back(tok);
            if (tok.type == TOKEN_EOF) {
                break;
            }
        }
        return tokens;
    }

    /**
     * @brief Access the underlying C `Lexer` for interop with C APIs.
     *
     * Prefer the typed methods above; only use this for C API callsites
     * that take `Lexer*` directly.
     */
    [[nodiscard]] Lexer* c_lexer() noexcept {
        return &lexer_;
    }
    [[nodiscard]] const Lexer* c_lexer() const noexcept {
        return &lexer_;
    }

   private:
    std::string_view source_;
    Lexer lexer_{};
};

}  // namespace vj

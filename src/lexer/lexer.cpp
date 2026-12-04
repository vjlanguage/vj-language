/**
 * @file src/lexer/lexer.cpp
 * @brief C++20 implementation of vj::lexer::Lexer.
 *
 * Production lexer implementation (replaces legacy lexer.c/keywords.c).
 *
 * The keyword table is embedded here as a static constexpr array (migrated
 * from keywords.c) using std::string_view for zero-copy comparisons.
 *
 * No extern "C" symbols here — those live in lexer_interop.cpp.
 */

#include "vj/lexer/lexer.hpp"
#include "vj/lexer/lexer_impl.hpp"

#include <array>
#include <cstdint>
#include <cstring>  // strlen
#include <string_view>

#ifdef VJ_USE_UTF8PROC
#include "utf8proc.h"
#endif

namespace vj::lexer {

// ---------------------------------------------------------------------------
// Keyword table — migrated from src/lexer/keywords.c
// Linear search over 56 entries; fast enough for typical token streams.
// ---------------------------------------------------------------------------
namespace {
struct KWEntry {
    std::string_view keyword;
    TokenType type;
};

constexpr std::array kKeywords = std::to_array<KWEntry>({ // NOLINT(readability-identifier-naming): internal keyword table follows C++ style
    {"if", TokenType::KW_IF},
    {"else", TokenType::KW_ELSE},
    {"elif", TokenType::KW_ELIF},
    {"while", TokenType::KW_WHILE},
    {"for", TokenType::KW_FOR},
    {"in", TokenType::KW_IN},
    {"break", TokenType::KW_BREAK},
    {"continue", TokenType::KW_CONTINUE},
    {"return", TokenType::KW_RETURN},
    {"func", TokenType::KW_FUNC},
    {"fn", TokenType::KW_FN},
    {"struct", TokenType::KW_STRUCT},
    {"enum", TokenType::KW_ENUM},
    {"impl", TokenType::KW_IMPL},
    {"interface", TokenType::KW_INTERFACE},
    {"type", TokenType::KW_TYPE},
    {"let", TokenType::KW_LET},
    {"mut", TokenType::KW_MUT},
    {"const", TokenType::KW_CONST},
    {"true", TokenType::KW_TRUE},
    {"false", TokenType::KW_FALSE},
    {"null", TokenType::KW_NULL},
    {"undefined", TokenType::KW_UNDEFINED},
    {"import", TokenType::KW_IMPORT},
    {"export", TokenType::KW_EXPORT},
    {"from", TokenType::KW_FROM},
    {"as", TokenType::KW_AS},
    {"pub", TokenType::KW_PUB},
    {"mod", TokenType::KW_MOD},
    {"use", TokenType::KW_USE},
    {"try", TokenType::KW_TRY},
    {"catch", TokenType::KW_CATCH},
    {"finally", TokenType::KW_FINALLY},
    {"throw", TokenType::KW_THROW},
    {"typeof", TokenType::KW_TYPEOF},
    {"instanceof", TokenType::KW_INSTANCEOF},
    {"new", TokenType::KW_NEW},
    {"delete", TokenType::KW_DELETE},
    {"this", TokenType::KW_THIS},
    {"super", TokenType::KW_SUPER},
    {"operator", TokenType::KW_OPERATOR},
    {"comptime", TokenType::KW_COMPTIME},
    {"macro", TokenType::KW_MACRO},
    {"match", TokenType::KW_MATCH},
    {"get", TokenType::KW_GET},
    {"set", TokenType::KW_SET},
    {"static", TokenType::KW_STATIC},
    {"readonly", TokenType::KW_READONLY},
    {"defer", TokenType::KW_DEFER},
    {"async", TokenType::KW_ASYNC},
    {"await", TokenType::KW_AWAIT},
    {"activity", TokenType::KW_ACTIVITY},
    {"effect", TokenType::KW_EFFECT},
});
}  // anonymous namespace

// ---------------------------------------------------------------------------
// Static keyword lookup — also exposed via keyword_lookup_impl() below
// ---------------------------------------------------------------------------
TokenType Lexer::keyword_lookup(std::string_view text) noexcept {
    for (const auto& e : kKeywords) {
        if (e.keyword.size() != text.size()) {
            continue;
        }
        if (e.keyword == text) {
            return e.type;
        }
    }
    return TokenType::IDENTIFIER;
}

// Free function used by lexer_interop.cpp
TokenType keyword_lookup_impl(std::string_view text) noexcept {
    return Lexer::keyword_lookup(text);
}

// ---------------------------------------------------------------------------
// Constructor
// ---------------------------------------------------------------------------
Lexer::Lexer(const char* source) noexcept
    : source_(source),
      start_(source),
      current_(source),
      line_(1),
      column_(1),
      last_type_(TokenType::EOF_),
      had_error_(false),
      interp_depth_(0),
      interp_quote_('\0'),
      interp_brace_depth_(0),
      at_line_start_(true),
      layout_pending_(false),
      layout_depth_(0),
      pending_dedents_(0),
      indent_stack_{0},
      synthetic_indent_{false},
      line_indent_(0),
      layout_header_indent_(0),
      workflow_header_candidate_(false) {}

// ---------------------------------------------------------------------------
// Public accessors
// ---------------------------------------------------------------------------
bool Lexer::is_at_end() const noexcept {
    return *current_ == '\0';
}
bool Lexer::had_error() const noexcept {
    return had_error_;
}
bool Lexer::in_interpolation() const noexcept {
    return interp_depth_ > 0;
}

// ---------------------------------------------------------------------------
// Private helpers — character classification (static, file-local)
// ---------------------------------------------------------------------------
namespace {
inline bool is_alpha(char c) noexcept {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}
inline bool is_digit(char c) noexcept {
    return c >= '0' && c <= '9';
}
inline bool is_alpha_numeric(char c) noexcept {
    return is_alpha(c) || is_digit(c);
}
inline bool is_hex_digit(char c) noexcept {
    return is_digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}
inline bool is_octal_digit(char c) noexcept {
    return c >= '0' && c <= '7';
}

#ifndef VJ_USE_UTF8PROC
inline bool is_utf8_continuation(unsigned char c) noexcept {
    return (c & 0xC0) == 0x80;
}
inline bool is_utf8_start(unsigned char c) noexcept {
    return (c & 0x80) != 0 && !is_utf8_continuation(c);
}
#endif
}  // anonymous namespace

// ---------------------------------------------------------------------------
// Private scanning primitives
// ---------------------------------------------------------------------------
char Lexer::peek() const noexcept {
    return *current_;
}

char Lexer::peek_next() const noexcept {
    if (is_at_end()) {
        return '\0';
    }
    return current_[1];
}

char Lexer::advance() noexcept {
    char const c = *current_++;
    if (c == '\n') {
        line_++;
        column_ = 1;
    } else {
        column_++;
    }
    return c;
}

bool Lexer::match(char expected) noexcept {
    if (is_at_end()) {
        return false;
    }
    if (*current_ != expected) {
        return false;
    }
    advance();
    return true;
}

void Lexer::skip_whitespace() noexcept {
    while (!is_at_end()) {
        char const c = peek();
        if (c == ' ' || c == '\t' || c == '\r') {
            advance();
        } else {
            break;
        }
    }
}

Token Lexer::make_token(TokenType type) noexcept {
    Token t;
    t.type = type;
    t.value = std::string_view(start_, static_cast<std::size_t>(current_ - start_));
    t.line = static_cast<uint32_t>(line_);
    t.column = static_cast<uint32_t>(column_ - static_cast<std::size_t>(current_ - start_));
    t.offset = static_cast<uint32_t>(start_ - source_);
    return t;
}

Token Lexer::make_layout_token(TokenType type) noexcept {
    Token t;
    t.type = type;
    t.value = std::string_view();
    t.line = static_cast<uint32_t>(line_);
    t.column = static_cast<uint32_t>(column_);
    t.offset = static_cast<uint32_t>(current_ - source_);
    return t;
}

Token Lexer::scan_line_start() noexcept {
    int indentation = 0;
    while (!is_at_end()) {
        if (peek() == ' ') {
            advance();
            indentation++;
        } else if (peek() == '\t') {
            advance();
            indentation += 4;
        } else {
            break;
        }
    }

    // Blank and comment-only lines do not affect the layout stack.
    if (peek() == '\n') {
        advance();
        return next_token();
    }
    if (peek() == '/' && peek_next() == '/') {
        scan_line_comment();
        if (peek() == '\n') advance();
        return next_token();
    }

    at_line_start_ = false;
    line_indent_ = indentation;
    int const current_indent = indent_stack_[layout_depth_];
    if (layout_pending_) {
        layout_pending_ = false;
        if (indentation <= layout_header_indent_ || layout_depth_ >= 31) {
            return error_token("Expected an indented block");
        }
        if (current_indent < layout_header_indent_) {
            if (layout_depth_ >= 30) return error_token("Layout nesting too deep");
            indent_stack_[++layout_depth_] = layout_header_indent_;
            synthetic_indent_[layout_depth_] = true;
        } else if (current_indent != layout_header_indent_) {
            return error_token("Inconsistent workflow header indentation");
        }
        indent_stack_[++layout_depth_] = indentation;
        synthetic_indent_[layout_depth_] = false;
        return make_layout_token(TokenType::INDENT);
    }

    if (layout_depth_ > 0 && indentation < current_indent) {
        while (layout_depth_ > 0 && indentation < indent_stack_[layout_depth_]) {
            const bool synthetic = synthetic_indent_[layout_depth_];
            --layout_depth_;
            if (!synthetic) ++pending_dedents_;
        }
        if (indentation != indent_stack_[layout_depth_]) {
            return error_token("Inconsistent indentation");
        }
        if (pending_dedents_ > 0) {
            --pending_dedents_;
            return make_layout_token(TokenType::DEDENT);
        }
    } else if (layout_depth_ > 0 && indentation != current_indent) {
        return error_token("Inconsistent indentation");
    }
    return next_token();
}

Token Lexer::error_token(const char* msg) noexcept {
    Token t;
    t.type = TokenType::ERROR;
    t.value = std::string_view(msg, std::strlen(msg));
    t.line = static_cast<uint32_t>(line_);
    t.column = static_cast<uint32_t>(column_);
    t.offset = static_cast<uint32_t>(current_ - source_);
    had_error_ = true;
    return t;
}

// ---------------------------------------------------------------------------
// String scanning (handles ${...} interpolation)
// ---------------------------------------------------------------------------
Token Lexer::scan_string(char quote) noexcept {
    while (peek() != quote && !is_at_end()) {
        // Interpolation start: ${
        if (peek() == '$' && peek_next() == '{') {
            std::size_t const content_before = static_cast<std::size_t>(current_ - start_ - 1);
            if (interp_depth_ >= 512) return error_token("String interpolation nesting limit exceeded");
            if (interp_depth_ > 0) {
                interp_saved_quotes_[interp_depth_ - 1] = interp_quote_;
                interp_saved_braces_[interp_depth_ - 1] = interp_brace_depth_;
            }
            ++interp_depth_;
            interp_quote_ = quote;
            interp_brace_depth_ = 0;
            if (content_before > 0) {
                return make_token(TokenType::STRING_PART);
            }
            advance();  // $
            advance();  // {
            return make_token(TokenType::INTERP_START);
        }
        if (peek() == '\\') {
            advance();
            if (!is_at_end()) {
                advance();
            }
        } else {
            advance();
        }
    }
    if (is_at_end()) {
        return error_token("Unterminated string");
    }
    advance();  // closing quote
    // Preserve the distinct char token for a single raw byte while retaining
    // single-quoted strings for longer text and escaped sequences.
    if (quote == '\'' && static_cast<std::size_t>(current_ - start_) == 3) {
        return make_token(TokenType::CHAR);
    }
    return make_token(TokenType::STRING);
}

Token Lexer::scan_string_continuation() noexcept {
    char const quote = interp_quote_;
    while (peek() != quote && !is_at_end()) {
        if (peek() == '$' && peek_next() == '{') {
            if (current_ > start_) {
                return make_token(TokenType::STRING_PART);
            }
            advance();  // $
            advance();  // {
            interp_brace_depth_ = 0;
            return make_token(TokenType::INTERP_START);
        }
        if (peek() == '\\') {
            advance();
            if (!is_at_end()) {
                advance();
            }
        } else {
            advance();
        }
    }
    if (is_at_end()) {
        return error_token("Unterminated interpolated string");
    }
    advance();  // closing quote
    interp_depth_--;
    if (interp_depth_ > 0) {
        interp_quote_ = interp_saved_quotes_[interp_depth_ - 1];
        interp_brace_depth_ = interp_saved_braces_[interp_depth_ - 1];
    } else {
        interp_quote_ = '\0';
        interp_brace_depth_ = 0;
    }
    return make_token(TokenType::STRING);
}

// ---------------------------------------------------------------------------
// Number scanning
// ---------------------------------------------------------------------------
Token Lexer::scan_number() noexcept { // NOLINT(readability-function-size): numeric literal scanning is one coupled radix/suffix state machine.
    const auto has_invalid_separator = [](const char* begin, const char* end) {
        if (begin == end) return true;
        for (const char* p = begin; p != end; ++p) {
            if (*p == '_' && (p == begin || p + 1 == end || p[-1] == '_' || p[1] == '_')) {
                return true;
            }
        }
        return false;
    };

    // Check for hex / binary / octal prefix
    if (start_[0] == '0' && !is_at_end()) {
        char const next = peek();
        if (next == 'x' || next == 'X') {
            advance();
            const char* digits_start = current_;
            while (is_hex_digit(peek()) || peek() == '_') {
                advance();
            }
            if (has_invalid_separator(digits_start, current_) || current_ == digits_start || is_alpha_numeric(peek())) {
                while (is_alpha_numeric(peek()) || peek() == '_') {
                    advance();
                }
                return error_token("Malformed hexadecimal literal");
            }
            return make_token(TokenType::HEX);
        }
        if (next == 'b' || next == 'B') {
            advance();
            const char* digits_start = current_;
            while (peek() == '0' || peek() == '1' || peek() == '_') {
                advance();
            }
            if (has_invalid_separator(digits_start, current_) || current_ == digits_start ||
                is_alpha_numeric(peek())) {
                while (is_alpha_numeric(peek()) || peek() == '_') {
                    advance();
                }
                return error_token("Malformed binary literal");
            }
            return make_token(TokenType::BINARY);
        }
        if (next == 'o' || next == 'O') {
            advance();
            const char* digits_start = current_;
            while (is_octal_digit(peek()) || peek() == '_') {
                advance();
            }
            if (has_invalid_separator(digits_start, current_) || current_ == digits_start ||
                is_alpha_numeric(peek())) {
                while (is_alpha_numeric(peek()) || peek() == '_') {
                    advance();
                }
                return error_token("Malformed octal literal");
            }
            return make_token(TokenType::OCTAL);
        }
    }

    while (is_digit(peek()) || peek() == '_') {
        advance();
    }

    bool is_float = false;
    if (has_invalid_separator(start_, current_)) {
        while (is_alpha_numeric(peek()) || peek() == '_') {
            advance();
        }
        return error_token("Malformed numeric separator");
    }

    // Fractional part
    if (peek() == '.' && is_digit(peek_next())) {
        is_float = true;
        advance();  // .
        const char* fraction_start = current_;
        while (is_digit(peek()) || peek() == '_') {
            advance();
        }
        if (has_invalid_separator(fraction_start, current_)) {
            while (is_alpha_numeric(peek()) || peek() == '_') {
                advance();
            }
            return error_token("Malformed numeric separator");
        }
    }

    // Exponent is valid for both integer mantissas (`1e3`) and fractions.
    if (peek() == 'e' || peek() == 'E') {
        is_float = true;
        advance();
        if (peek() == '+' || peek() == '-') {
            advance();
        }
        const char* exponent_start = current_;
        while (is_digit(peek()) || peek() == '_') {
            advance();
        }
        if (has_invalid_separator(exponent_start, current_)) {
            while (is_alpha_numeric(peek()) || peek() == '_') {
                advance();
            }
            return error_token("Malformed numeric separator");
        }
        if (current_ == exponent_start) {
            while (is_alpha_numeric(peek()) || peek() == '_') {
                advance();
            }
            return error_token("Malformed numeric exponent");
        }
    }

    return make_token(is_float ? TokenType::FLOAT : TokenType::INTEGER);
}

// ---------------------------------------------------------------------------
// Identifier / keyword scanning
// ---------------------------------------------------------------------------
Token Lexer::scan_identifier() noexcept {
    while (true) {
        char const c = peek();
        if (is_alpha_numeric(c) || c == '_') {
            advance();
            continue;
        }
#ifdef VJ_USE_UTF8PROC
        // UTF-8 continuation handled via advance
        if ((unsigned char)c >= 0x80) {
            advance();
            continue;
        }
#else
        if (is_utf8_start((unsigned char)c)) {
            advance();
            while (is_utf8_continuation((unsigned char)peek())) {
                advance();
            }
            continue;
        }
#endif
        break;
    }
    std::string_view const text(start_, static_cast<std::size_t>(current_ - start_));
    bool const previous_workflow_header = workflow_header_candidate_;
    bool const workflow_header = text == "parallel" || text == "join" || text == "retry" ||
                                 text == "timeout" || text == "body" || text == "onTimeout" ||
                                 text == "choose" || text == "when" || text == "else" || text == "race" ||
                                 text == "foreach" || text == "parallelFor" || text == "map" ||
                                 text == "compensate" || text == "once";
    bool const workflow_header_part = text == "all" || text == "max" || text == "ms" || text == "s" ||
                                      text == "firstSuccess";
    // A choice arm's condition may contain identifiers, member accesses, and
    // literals before its trailing colon. The candidate is cleared at a
    // physical line break unless that colon opened a layout block.
    workflow_header_candidate_ = workflow_header || workflow_header_part ||
                                 (previous_workflow_header && text != "parallel");
    TokenType const type = keyword_lookup(text);
    return make_token(type);
}

// ---------------------------------------------------------------------------
// Comment scanning
// ---------------------------------------------------------------------------
void Lexer::scan_line_comment() noexcept {
    while (peek() != '\n' && !is_at_end()) {
        advance();
    }
}

bool Lexer::scan_block_comment() noexcept {
    while (!is_at_end()) {
        if (peek() == '*' && peek_next() == '/') {
            advance();  // *
            advance();  // /
            return true;
        }
        advance();
    }
    return false;  // unterminated
}

// ---------------------------------------------------------------------------
// Preprocessor directive scanning
// ---------------------------------------------------------------------------
Token Lexer::scan_preprocessor() noexcept {
    while (peek() == ' ' || peek() == '\t') {
        advance();
    }

    const char* dir_start = current_;
    while (is_alpha(peek())) {
        advance();
    }
    std::size_t const len = static_cast<std::size_t>(current_ - dir_start);

    if (len == 2 && std::strncmp(dir_start, "if", 2) == 0) {
        return make_token(TokenType::PP_IF);
    }
    if (len == 4 && std::strncmp(dir_start, "else", 4) == 0) {
        return make_token(TokenType::PP_ELSE);
    }
    if (len == 4 && std::strncmp(dir_start, "elif", 4) == 0) {
        return make_token(TokenType::PP_ELIF);
    }
    if (len == 5 && std::strncmp(dir_start, "endif", 5) == 0) {
        return make_token(TokenType::PP_ENDIF);
    }
    if (len == 6 && std::strncmp(dir_start, "define", 6) == 0) {
        return make_token(TokenType::PP_DEFINE);
    }
    if (len == 5 && std::strncmp(dir_start, "undef", 5) == 0) {
        return make_token(TokenType::PP_UNDEF);
    }
    return error_token("Unknown preprocessor directive");
}

// ---------------------------------------------------------------------------
// Public API: continue_string
// ---------------------------------------------------------------------------
Token Lexer::continue_string() noexcept {
    if (interp_depth_ == 0) {
        return error_token("Not inside string interpolation");
    }
    start_ = current_;
    Token token = scan_string_continuation();
    last_type_ = token.type;
    return token;
}

// ---------------------------------------------------------------------------
// Public API: next_token  (main lexer loop)
// ---------------------------------------------------------------------------
Token Lexer::next_token() noexcept { // NOLINT(readability-function-size): tokenization is one ordered lexer state machine.
    while (true) {
        if (pending_dedents_ > 0) {
            --pending_dedents_;
            return make_layout_token(TokenType::DEDENT);
        }

        if (at_line_start_) {
            Token const layout_token = scan_line_start();
            if (layout_token.type == TokenType::INDENT ||
                layout_token.type == TokenType::DEDENT ||
                layout_token.type == TokenType::ERROR) {
                last_type_ = layout_token.type;
                return layout_token;
            }
            return layout_token;
        }

        skip_whitespace();

        if (is_at_end()) {
            if (layout_depth_ > 0) {
                --layout_depth_;
                return make_layout_token(TokenType::DEDENT);
            }
            start_ = current_;
            return make_token(TokenType::EOF_);
        }

        start_ = current_;

        // Inside interpolation: re-check for ${
        if (interp_depth_ > 0 && peek() == '$' && peek_next() == '{') {
            advance();  // $
            advance();  // {
            interp_brace_depth_ = 0;
            Token t = make_token(TokenType::INTERP_START);
            last_type_ = TokenType::INTERP_START;
            return t;
        }

#ifndef VJ_USE_UTF8PROC
        // UTF-8 identifier start (non-ASCII)
        if (is_utf8_start((unsigned char)*current_)) {
            Token t = scan_identifier();
            last_type_ = t.type;
            return t;
        }
#else
        if ((unsigned char)*current_ >= 0x80) {
            Token t = scan_identifier();
            last_type_ = t.type;
            return t;
        }
#endif

        char const c = advance();

        // Newlines — Go-style semicolon insertion
        if (c == '\n') {
            at_line_start_ = true;
            using TT = TokenType;
            switch (last_type_) {
                case TT::IDENTIFIER:
                case TT::INTEGER:
                case TT::FLOAT:
                case TT::HEX:
                case TT::BINARY:
                case TT::OCTAL:
                case TT::STRING:
                case TT::INTERP_END:
                case TT::CHAR:
                case TT::KW_RETURN:
                case TT::KW_BREAK:
                case TT::KW_CONTINUE:
                case TT::KW_TRUE:
                case TT::KW_FALSE:
                case TT::KW_NULL:
                case TT::KW_UNDEFINED:
                case TT::KW_THIS:
                case TT::KW_SUPER:
                case TT::RPAREN:
                case TT::RBRACE:
                case TT::RBRACKET:
                case TT::INCREMENT:
                case TT::DECREMENT: {
                    Token t = make_token(TokenType::NEWLINE);
                    last_type_ = TokenType::NEWLINE;
                    layout_pending_ = false;
                    workflow_header_candidate_ = false;
                    return t;
                }
                case TT::COLON: {
                    if (!workflow_header_candidate_) {
                        workflow_header_candidate_ = false;
                        continue;
                    }
                    Token t = make_token(TokenType::NEWLINE);
                    last_type_ = TokenType::NEWLINE;
                    layout_pending_ = true;
                    layout_header_indent_ = line_indent_;
                    workflow_header_candidate_ = false;
                    return t;
                }
                default:
                    workflow_header_candidate_ = false;
                    continue;  // skip newline
            }
        }

        // Comments
        if (c == '/') {
            if (match('/')) {
                scan_line_comment();
                continue;
            }
            if (match('*')) {
                if (!scan_block_comment()) {
                    return error_token("Unterminated block comment");
                }
                continue;
            }
            if (match('=')) {
                Token t = make_token(TokenType::SLASH_ASSIGN);
                last_type_ = TokenType::SLASH_ASSIGN;
                return t;
            }
            Token t = make_token(TokenType::SLASH);
            last_type_ = TokenType::SLASH;
            return t;
        }

        // Preprocessor / attributes starting with #
        if (c == '#') {
            if (peek() == '[') {
                advance();  // [
                int depth = 1;
                while (depth > 0 && !is_at_end()) {
                    char const ch = advance();
                    if (ch == '[') {
                        depth++;
                    } else if (ch == ']') {
                        depth--;
                    }
                }
                continue;
            }
            Token t = scan_preprocessor();
            last_type_ = t.type;
            return t;
        }

        // Identifiers / keywords
        if (is_alpha(c)) {
            Token t = scan_identifier();
            last_type_ = t.type;
            return t;
        }

        // Numbers
        if (is_digit(c)) {
            Token t = scan_number();
            last_type_ = t.type;
            return t;
        }

        // Strings (double, single, and backtick template quotes)
        if (c == '"' || c == '\'' || c == '`') {
            Token t = scan_string(c);
            last_type_ = t.type;
            return t;
        }

        // Operators and delimiters
        TokenType type = TokenType::ERROR;
        switch (c) {
            case '(':
                type = TokenType::LPAREN;
                break;
            case ')':
                type = TokenType::RPAREN;
                break;
            case '{':
                if (interp_depth_ > 0) {
                    interp_brace_depth_++;
                }
                type = TokenType::LBRACE;
                break;
            case '}':
                if (interp_depth_ > 0 && interp_brace_depth_ == 0) {
                    Token t = make_token(TokenType::INTERP_END);
                    last_type_ = TokenType::INTERP_END;
                    start_ = current_;
                    return t;
                } else if (interp_depth_ > 0) {
                    interp_brace_depth_--;
                }
                type = TokenType::RBRACE;
                break;
            case '[':
                type = TokenType::LBRACKET;
                break;
            case ']':
                type = TokenType::RBRACKET;
                break;
            case ';':
                type = TokenType::SEMICOLON;
                break;
            case ':':
                type = match(':') ? TokenType::SCOPE : TokenType::COLON;
                break;
            case ',':
                type = TokenType::COMMA;
                break;
            case '?':
                if (match('.')) {
                    type = TokenType::QUESTION_DOT;
                } else if (match('?')) {
                    type = TokenType::QUESTION_QUESTION;
                } else if (match(':')) {
                    type = TokenType::QUESTION_COLON;
                } else {
                    type = TokenType::QUESTION;
                }
                break;
            case '@':
                type = TokenType::AT;
                break;
            case '~':
                type = TokenType::BIT_NOT;
                break;
            case '.':
                if (match('.')) {
                    if (match('.')) {
                        type = TokenType::ELLIPSIS;
                    } else if (match('=')) {
                        type = TokenType::DOT_DOT_EQ;
                    } else {
                        type = TokenType::DOT_DOT;
                    }
                } else {
                    type = TokenType::DOT;
                }
                break;
            case '+':
                if (match('+')) {
                    type = TokenType::INCREMENT;
                } else if (match('=')) {
                    type = TokenType::PLUS_ASSIGN;
                } else {
                    type = TokenType::PLUS;
                }
                break;
            case '-':
                if (match('-')) {
                    type = TokenType::DECREMENT;
                } else if (match('=')) {
                    type = TokenType::MINUS_ASSIGN;
                } else if (match('>')) {
                    type = TokenType::ARROW;
                } else {
                    type = TokenType::MINUS;
                }
                break;
            case '*':
                if (match('*')) {
                    type = TokenType::POWER;
                } else if (match('=')) {
                    type = TokenType::STAR_ASSIGN;
                } else {
                    type = TokenType::STAR;
                }
                break;
            case '/':
                type = match('=') ? TokenType::SLASH_ASSIGN : TokenType::SLASH;
                break;
            case '%':
                type = match('=') ? TokenType::MODULO_ASSIGN : TokenType::MODULO;
                break;
            case '=':
                if (match('=')) {
                    type = TokenType::EQUAL;
                } else if (match('>')) {
                    type = TokenType::FAT_ARROW;
                } else {
                    type = TokenType::ASSIGN;
                }
                break;
            case '!':
                type = match('=') ? TokenType::NOT_EQUAL : TokenType::NOT;
                break;
            case '<':
                if (match('<')) {
                    type = TokenType::LEFT_SHIFT;
                } else if (match('=')) {
                    type = TokenType::LESS_EQUAL;
                } else {
                    type = TokenType::LESS;
                }
                break;
            case '>':
                if (match('>')) {
                    type = TokenType::RIGHT_SHIFT;
                } else if (match('=')) {
                    type = TokenType::GREATER_EQUAL;
                } else {
                    type = TokenType::GREATER;
                }
                break;
            case '&':
                type = match('&') ? TokenType::AND : TokenType::BIT_AND;
                break;
            case '|':
                type = match('|') ? TokenType::OR : TokenType::BIT_OR;
                break;
            case '^':
                type = TokenType::BIT_XOR;
                break;
            default:
                return error_token("Unexpected character");
        }

        Token t = make_token(type);
        last_type_ = type;
        return t;
    }  // while (true)
}

}  // namespace vj::lexer

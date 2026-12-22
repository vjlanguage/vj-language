#pragma once

#include "vj/ast.hpp"
#include "vj/llstar_parser.hpp"
#include "vj/parser/llstar_parser_handle.hpp"
#include "vj/parser/token_view.hpp"

#include <string_view>
#include <type_traits>

namespace vj::parser {

/**
 * @brief Borrowed, value-semantic diagnostic returned by a parser session.
 *
 * Message and lexeme remain owned by the session and are valid while the
 * session and its arena remain alive. The location is copied into the value.
 */
struct ParserDiagnosticView final {
    bool has_error = false;
    std::string_view message{};
    std::string_view lexeme{};
    ParserTokenLocation location{};
};

static_assert(std::is_trivially_copyable_v<ParserDiagnosticView>);

class ParserSession {
public:
    static ParserSession* create(const char* source, Arena* arena, Preprocessor* pp = nullptr);
    static void destroy(ParserSession* session);

    ASTProgram* parse_program();
    ASTNode* parse_statement();
    ASTNode* parse_expression();
    ASTNode* parse_declaration();
    ASTNode* parse_type();

    void set_suppress_diagnostics(bool suppress);
    void set_editor_member_recovery(bool enabled);
    bool has_errors() const;
    int error_count() const;
    const char* error_message() const;
    const char* error_lexeme() const;
    size_t error_lexeme_length() const;
    ParserTokenLocation error_location() const;
    [[nodiscard]] ParserDiagnosticView diagnostic() const noexcept;
    int parse_count() const { return parse_count_; }

private:
    // The parser is created successfully before a session is materialized and
    // is arena-borrowed for the session lifetime. A reference makes that
    // non-null invariant explicit in the C++ implementation surface.
    explicit ParserSession(LLStarParser* parser) : parser_(parser) {}
    ~ParserSession() noexcept = default;

    LLStarParserHandle parser_;
    int parse_count_ = 0;
};

class ParserSessionGuard final {
public:
    explicit ParserSessionGuard(ParserSession* session = nullptr) noexcept : session_(session) {}
    ~ParserSessionGuard() noexcept { reset(); }

    ParserSessionGuard(const ParserSessionGuard&) = delete;
    ParserSessionGuard& operator=(const ParserSessionGuard&) = delete;
    ParserSessionGuard(ParserSessionGuard&& other) noexcept : session_(other.release()) {}
    ParserSessionGuard& operator=(ParserSessionGuard&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    [[nodiscard]] static ParserSessionGuard create(const char* source, Arena* arena,
                                                    Preprocessor* pp = nullptr) {
        return ParserSessionGuard(ParserSession::create(source, arena, pp));
    }
    [[nodiscard]] explicit operator bool() const noexcept { return session_ != nullptr; }
    [[nodiscard]] ParserSession* raw() const noexcept { return session_; }
    [[nodiscard]] ParserSession* operator->() const noexcept { return session_; }
    [[nodiscard]] ParserSession* release() noexcept {
        ParserSession* result = session_;
        session_ = nullptr;
        return result;
    }
    void reset(ParserSession* session = nullptr) noexcept {
        if (session_) ParserSession::destroy(session_);
        session_ = session;
    }

private:
    ParserSession* session_;
};

static_assert(!std::is_copy_constructible_v<ParserSessionGuard>);
static_assert(std::is_move_constructible_v<ParserSessionGuard>);

}  // namespace vj::parser

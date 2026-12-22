/**
 * @file parser_session.cpp
 * @brief Typed C++ parser session backed exclusively by LL(*).
 */

#include <new>

#include "vj/arena.hpp"
#include "vj/ast.hpp"
#include "vj/llstar_parser.hpp"
#include "vj/parser/llstar_parse_impl.hpp"
#include "vj/parser/llstar_parser_impl.hpp"
#include "vj/parser/parser_session.hpp"
#include "vj/parser/llstar_util_impl.hpp"
#include "vj/preprocessor.hpp"

namespace vj::parser {

ParserSession* ParserSession::create(const char* source, Arena* arena, Preprocessor* pp) {
    if (!source || !arena) {
        return nullptr;
    }
    LLStarParser* parser = llstar_parser_create_with_preprocessor_impl(source, arena, pp);
    if (!parser) {
        return nullptr;
    }
    void* storage = arena_alloc(arena, sizeof(ParserSession));
    if (!storage) {
        return nullptr;
    }
    return new (storage) ParserSession(parser);
}

void ParserSession::destroy(ParserSession* session) {
    if (!session) {
        return;
    }
    session->~ParserSession();
}

ASTProgram* ParserSession::parse_program() {
    ++parse_count_;
    return reinterpret_cast<ASTProgram*>(llstar_parse_program_impl(parser_.get()));
}

ASTNode* ParserSession::parse_statement() {
    ++parse_count_;
    return llstar_parse_statement_impl(parser_.get());
}

ASTNode* ParserSession::parse_expression() {
    ++parse_count_;
    return llstar_parse_expression_impl(parser_.get());
}

ASTNode* ParserSession::parse_declaration() {
    ++parse_count_;
    return llstar_parse_declaration_impl(parser_.get());
}

ASTNode* ParserSession::parse_type() {
    ++parse_count_;
    return llstar_parse_rule_impl(parser_.get(), RULE_TYPE);
}

void ParserSession::set_editor_member_recovery(bool enabled) {
    llstar_set_editor_member_recovery_impl(parser_.get(), enabled);
}

void ParserSession::set_suppress_diagnostics(bool suppress) {
    llstar_parser_set_suppress_diagnostics_impl(parser_.get(), suppress);
}

bool ParserSession::has_errors() const {
    return llstar_has_errors_impl(parser_.get());
}

int ParserSession::error_count() const {
    return llstar_error_count_impl(parser_.get());
}

const char* ParserSession::error_message() const {
    return llstar_error_message_impl(parser_.get());
}

const char* ParserSession::error_lexeme() const {
    return llstar_error_lexeme_impl(parser_.get());
}

size_t ParserSession::error_lexeme_length() const {
    return llstar_error_lexeme_length_impl(parser_.get());
}

ParserTokenLocation ParserSession::error_location() const {
    return llstar_error_location_impl(parser_.get());
}

ParserDiagnosticView ParserSession::diagnostic() const noexcept {
    if (!parser_.valid()) {
        return {};
    }

    const char* message = error_message();
    const char* lexeme = error_lexeme();
    const size_t lexeme_length = error_lexeme_length();
    return ParserDiagnosticView{
        has_errors(),
        message ? std::string_view(message) : std::string_view{},
        lexeme ? std::string_view(lexeme, lexeme_length) : std::string_view{},
        error_location(),
    };
}

}  // namespace vj::parser

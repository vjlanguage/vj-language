#pragma once

/**
 * @file error_suggest_view.hpp
 * @brief C++20 typed token overloads for parser error suggestions.
 */

#include "vj/error_suggest.hpp"
#include "vj/parser/token_view.hpp"

#include <string_view>

namespace vj::parser {

/**
 * Non-owning C++ view of the ABI suggestion context.
 *
 * Token identity is canonical in the lexer enum and the lexeme remains owned
 * by the parser/source buffer. The legacy SuggestionContext layout stays at
 * the C ABI boundary.
 */
struct SuggestionContextView {
    ParserTokenKind expected = ParserTokenKind::ERROR;
    ParserTokenKind found = ParserTokenKind::ERROR;
    ParserTokenKind previous = ParserTokenKind::ERROR;
    std::string_view found_lexeme{};
    int loop_depth = 0;
    int func_depth = 0;
    bool in_expression = false;
    bool at_statement_start = false;

    [[nodiscard]] static SuggestionContextView from(
        const ::SuggestionContext* context) noexcept {
        if (!context) {
            return {};
        }
        return SuggestionContextView{
            parser_token_kind(context->expected),
            parser_token_kind(context->found),
            parser_token_kind(context->previous),
            context->found_lexeme
                ? std::string_view(context->found_lexeme, context->found_length)
                : std::string_view{},
            context->loop_depth,
            context->func_depth,
            context->in_expression,
            context->at_statement_start,
        };
    }
};

}  // namespace vj::parser

const char* token_friendly_name(vj::parser::ParserTokenKind type);
bool are_commonly_confused(vj::parser::ParserTokenKind a,
                           vj::parser::ParserTokenKind b);
vj::parser::ParserTokenKind get_matching_delimiter(
    vj::parser::ParserTokenKind opening);
bool is_likely_typo(vj::parser::ParserTokenKind found, const char* found_lexeme,
                    size_t found_length, vj::parser::ParserTokenKind expected);

void suggest_for_missing_token(const vj::parser::SuggestionContextView& context,
                               SuggestionResult* result);
void suggest_for_unexpected_token(const vj::parser::SuggestionContextView& context,
                                  SuggestionResult* result);
void suggest_for_context_error(const vj::parser::SuggestionContextView& context,
                               int error_code, SuggestionResult* result);
void suggest_for_error(const vj::parser::SuggestionContextView& context,
                       std::string_view error_message, SuggestionResult* result);

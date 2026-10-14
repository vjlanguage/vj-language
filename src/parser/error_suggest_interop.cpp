#include "vj/error_suggest.hpp"
#include "vj/error_suggest_view.hpp"
#include "vj/parser/error_suggest_impl.hpp"

extern "C" {

const char* token_friendly_name(VJTokenType type) {
    return vj::parser::token_friendly_name_impl(vj::parser::parser_token_kind(type));
}

bool are_commonly_confused(VJTokenType a, VJTokenType b) {
    return vj::parser::are_commonly_confused_impl(vj::parser::parser_token_kind(a),
                                                  vj::parser::parser_token_kind(b));
}

VJTokenType get_matching_delimiter(VJTokenType opening) {
    return static_cast<VJTokenType>(static_cast<int>(vj::parser::get_matching_delimiter_impl(
        vj::parser::parser_token_kind(opening))));
}

bool is_likely_typo(VJTokenType found, const char* found_lexeme,
                    size_t found_length, VJTokenType expected) {
    return vj::parser::is_likely_typo_impl(vj::parser::parser_token_kind(found), found_lexeme,
                                           found_length, vj::parser::parser_token_kind(expected));
}

void suggestion_context_init(SuggestionContext* ctx) {
    vj::parser::suggestion_context_init_impl(ctx);
}

void suggest_for_missing_token(const SuggestionContext* ctx,
                               SuggestionResult* result) {
    vj::parser::suggest_for_missing_token_impl(vj::parser::SuggestionContextView::from(ctx), result);
}

void suggest_for_unexpected_token(const SuggestionContext* ctx,
                                  SuggestionResult* result) {
    vj::parser::suggest_for_unexpected_token_impl(vj::parser::SuggestionContextView::from(ctx), result);
}

void suggest_for_context_error(const SuggestionContext* ctx, int error_code,
                               SuggestionResult* result) {
    vj::parser::suggest_for_context_error_impl(vj::parser::SuggestionContextView::from(ctx), error_code, result);
}

void suggest_for_error(const SuggestionContext* ctx, const char* error_message,
                       SuggestionResult* result) {
    vj::parser::suggest_for_error_impl(vj::parser::SuggestionContextView::from(ctx),
                                       error_message ? std::string_view(error_message) : std::string_view{},
                                       result);
}

size_t format_suggestion(const ErrorSuggestion* suggestion, char* buffer,
                         size_t buffer_size) {
    return vj::parser::format_suggestion_impl(suggestion, buffer, buffer_size);
}

size_t format_suggestions(const SuggestionResult* result, char* buffer,
                         size_t buffer_size) {
    return vj::parser::format_suggestions_impl(result, buffer, buffer_size);
}

}

void suggest_for_missing_token(const vj::parser::SuggestionContextView& context,
                               SuggestionResult* result) {
    vj::parser::suggest_for_missing_token_impl(context, result);
}

void suggest_for_unexpected_token(const vj::parser::SuggestionContextView& context,
                                  SuggestionResult* result) {
    vj::parser::suggest_for_unexpected_token_impl(context, result);
}

void suggest_for_context_error(const vj::parser::SuggestionContextView& context,
                               int error_code, SuggestionResult* result) {
    vj::parser::suggest_for_context_error_impl(context, error_code, result);
}

void suggest_for_error(const vj::parser::SuggestionContextView& context,
                       std::string_view error_message, SuggestionResult* result) {
    vj::parser::suggest_for_error_impl(context, error_message, result);
}

const char* token_friendly_name(vj::parser::ParserTokenKind type) {
    return vj::parser::token_friendly_name_impl(type);
}

bool are_commonly_confused(vj::parser::ParserTokenKind a,
                           vj::parser::ParserTokenKind b) {
    return vj::parser::are_commonly_confused_impl(a, b);
}

vj::parser::ParserTokenKind get_matching_delimiter(
    vj::parser::ParserTokenKind opening) {
    return vj::parser::get_matching_delimiter_impl(opening);
}

bool is_likely_typo(vj::parser::ParserTokenKind found, const char* found_lexeme,
                    size_t found_length, vj::parser::ParserTokenKind expected) {
    return vj::parser::is_likely_typo_impl(found, found_lexeme, found_length, expected);
}

#pragma once

#include "vj/error_suggest.hpp"
#include "vj/error_suggest_view.hpp"
#include "vj/parser/token_view.hpp"

namespace vj::parser {

const char* token_friendly_name_impl(ParserTokenKind type);
bool are_commonly_confused_impl(ParserTokenKind a, ParserTokenKind b);
ParserTokenKind get_matching_delimiter_impl(ParserTokenKind opening);
bool is_likely_typo_impl(ParserTokenKind found, const char* found_lexeme,
                         size_t found_length, ParserTokenKind expected);
void suggestion_context_init_impl(SuggestionContext* ctx);
void suggest_for_missing_token_impl(const SuggestionContextView& ctx,
                                    SuggestionResult* result);
void suggest_for_unexpected_token_impl(const SuggestionContextView& ctx,
                                      SuggestionResult* result);
void suggest_for_context_error_impl(const SuggestionContextView& ctx, int error_code,
                                    SuggestionResult* result);
void suggest_for_error_impl(const SuggestionContextView& ctx,
                            std::string_view error_message, SuggestionResult* result);
size_t format_suggestion_impl(const ErrorSuggestion* suggestion, char* buffer,
                              size_t buffer_size);
size_t format_suggestions_impl(const SuggestionResult* result, char* buffer,
                               size_t buffer_size);

}  // namespace vj::parser

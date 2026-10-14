#pragma once

/**
 * @file llstar_view.hpp
 * @brief C++20 typed token utilities for the LL(*) parser.
 *
 * Separate from llstar_parser.hpp so C-compatible fixtures can keep including
 * the legacy declarations inside an enclosing extern "C" block.
 */

#include "vj/llstar_parser.hpp"
#include "vj/parser/token_view.hpp"

bool llstar_match(LLStarParser* parser, vj::parser::ParserTokenKind expected);
bool llstar_match_text(LLStarParser* parser, vj::parser::ParserTokenKind type,
                       const char* text);
void llstar_error_expected(LLStarParser* parser, vj::parser::ParserTokenKind expected);

[[nodiscard]] vj::parser::ParserTokenView llstar_current_token_view(LLStarParser* parser);
[[nodiscard]] vj::parser::ParserTokenView llstar_lookahead_view(LLStarParser* parser, int k);
[[nodiscard]] vj::parser::ParserTokenView llstar_history_token_view(LLStarParser* parser,
                                                                    int index);
[[nodiscard]] vj::parser::ParserTokenLocation llstar_error_location_view(LLStarParser* parser);
[[nodiscard]] std::string_view llstar_error_lexeme_view(LLStarParser* parser);

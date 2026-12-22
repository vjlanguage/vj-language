#pragma once

#include "vj/llstar_parser.hpp"

namespace vj::parser {

LLStarParser* llstar_parser_create_impl(const char* source, Arena* arena);
LLStarParser* llstar_parser_create_with_preprocessor_impl(const char* source, Arena* arena,
                                                          Preprocessor* pp);
LLStarParser* llstar_parser_create_from_lexer_impl(Lexer* lexer, Arena* arena);
LLStarParser* llstar_parser_create_from_lexer_with_preprocessor_impl(Lexer* lexer, Arena* arena,
                                                                     Preprocessor* pp);
void llstar_set_editor_member_recovery_impl(LLStarParser* parser, bool enabled);
void llstar_parser_set_suppress_diagnostics_impl(LLStarParser* parser, bool suppress);
void llstar_parser_destroy_impl(LLStarParser* parser);

}  // namespace vj::parser

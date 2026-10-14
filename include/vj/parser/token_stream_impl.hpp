#pragma once

#include "vj/token_stream.hpp"
#include "vj/parser/token_view.hpp"

namespace vj::parser {

ParserTokenView token_stream_current_view_impl(TokenStream* stream) noexcept;
const Lexer* token_stream_lexer_impl(const TokenStream* stream) noexcept;

TokenStream* token_stream_create_impl(Lexer* lexer, Arena* arena);
TokenStream* token_stream_create_with_preprocessor_impl(Lexer* lexer, Arena* arena,
                                                        Preprocessor* pp);
bool token_stream_init_impl(TokenStream* stream, Lexer* lexer, Arena* arena);
bool token_stream_init_with_preprocessor_impl(TokenStream* stream, Lexer* lexer, Arena* arena,
                                             Preprocessor* pp);
void token_stream_destroy_impl(TokenStream* stream);
void token_stream_destroy_contents_impl(TokenStream* stream);
Token* token_stream_LA_impl(TokenStream* stream, int k);
Token* token_stream_current_impl(TokenStream* stream);
void token_stream_consume_impl(TokenStream* stream);
int token_stream_mark_impl(TokenStream* stream);
void token_stream_rewind_impl(TokenStream* stream, int marker);
void token_stream_release_impl(TokenStream* stream, int marker);
bool token_stream_seek_impl(TokenStream* stream, size_t position);
size_t token_stream_position_impl(const TokenStream* stream);
bool token_stream_is_eof_impl(const TokenStream* stream);
size_t token_stream_size_impl(const TokenStream* stream);
bool token_stream_reset_impl(TokenStream* stream);

}  // namespace vj::parser

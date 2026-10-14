#include "vj/parser/token_stream_impl.hpp"

extern "C" {

TokenStream* token_stream_create(Lexer* lexer, Arena* arena) {
    return vj::parser::token_stream_create_impl(lexer, arena);
}

TokenStream* token_stream_create_with_preprocessor(Lexer* lexer, Arena* arena, Preprocessor* pp) {
    return vj::parser::token_stream_create_with_preprocessor_impl(lexer, arena, pp);
}

bool token_stream_init(TokenStream* stream, Lexer* lexer, Arena* arena) {
    return vj::parser::token_stream_init_impl(stream, lexer, arena);
}

bool token_stream_init_with_preprocessor(TokenStream* stream, Lexer* lexer, Arena* arena,
                                         Preprocessor* pp) {
    return vj::parser::token_stream_init_with_preprocessor_impl(stream, lexer, arena, pp);
}

void token_stream_destroy(TokenStream* stream) {
    vj::parser::token_stream_destroy_impl(stream);
}

void token_stream_destroy_contents(TokenStream* stream) {
    vj::parser::token_stream_destroy_contents_impl(stream);
}

Token* token_stream_LA(TokenStream* stream, int k) {
    return vj::parser::token_stream_LA_impl(stream, k);
}

Token* token_stream_current(TokenStream* stream) {
    return vj::parser::token_stream_current_impl(stream);
}

void token_stream_consume(TokenStream* stream) {
    vj::parser::token_stream_consume_impl(stream);
}

int token_stream_mark(TokenStream* stream) {
    return vj::parser::token_stream_mark_impl(stream);
}

void token_stream_rewind(TokenStream* stream, int marker) {
    vj::parser::token_stream_rewind_impl(stream, marker);
}

void token_stream_release(TokenStream* stream, int marker) {
    vj::parser::token_stream_release_impl(stream, marker);
}

bool token_stream_seek(TokenStream* stream, size_t position) {
    return vj::parser::token_stream_seek_impl(stream, position);
}

size_t token_stream_position(const TokenStream* stream) {
    return vj::parser::token_stream_position_impl(stream);
}

bool token_stream_is_eof(const TokenStream* stream) {
    return vj::parser::token_stream_is_eof_impl(stream);
}

size_t token_stream_size(const TokenStream* stream) {
    return vj::parser::token_stream_size_impl(stream);
}

bool token_stream_reset(TokenStream* stream) {
    return vj::parser::token_stream_reset_impl(stream);
}

}  // extern "C"

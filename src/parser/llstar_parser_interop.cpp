#include "vj/llstar_parser.hpp"
#include "vj/parser/llstar_parser_impl.hpp"

LLStarParser* llstar_parser_create(const char* source, Arena* arena) {
    return vj::parser::llstar_parser_create_impl(source, arena);
}
LLStarParser* llstar_parser_create_with_preprocessor(const char* source, Arena* arena,
                                                      Preprocessor* pp) {
    return vj::parser::llstar_parser_create_with_preprocessor_impl(source, arena, pp);
}
LLStarParser* llstar_parser_create_from_lexer(Lexer* lexer, Arena* arena) {
    return vj::parser::llstar_parser_create_from_lexer_impl(lexer, arena);
}
LLStarParser* llstar_parser_create_from_lexer_with_preprocessor(Lexer* lexer, Arena* arena,
                                                                Preprocessor* pp) {
    return vj::parser::llstar_parser_create_from_lexer_with_preprocessor_impl(lexer, arena, pp);
}
void llstar_parser_set_suppress_diagnostics(LLStarParser* parser, bool suppress) {
    vj::parser::llstar_parser_set_suppress_diagnostics_impl(parser, suppress);
}
void llstar_parser_destroy(LLStarParser* parser) {
    vj::parser::llstar_parser_destroy_impl(parser);
}

#include "vj/ast.hpp"
#include "../parser/llstar_test_helpers.h"
#include "vj/arena.hpp"
#include "vj/token.hpp"


#include <cstdio>
#include <cstdlib>
#include <cstring>


int main(void) {
    // Test just the parsing, not AST construction
    const char* code = "func add() { }";

    printf("Testing: %s\n", code);

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    Lexer lexer;
    lexer_init(&lexer, code);

    printf("Tokenizing...\n");
    size_t token_count = 0;
    Token token;
    do {
        token = lexer_next_token(&lexer);
        ++token_count;
    } while (token.type != TOKEN_EOF && token.type != TOKEN_ERROR);
    printf("Got %zu tokens\n", token_count);

    // Create parser
    printf("Creating parser...\n");
    lexer_init(&lexer, code);
    LLStarParser* parser = llstar_parser_create(source, arena);

    printf("Parsing program...\n");
    ASTProgram const* ast = llstar_parse_program(parser);

    if (ast) {
        printf("✓ Parse succeeded\n");
    } else {
        printf("✗ Parse failed\n");
    }

    arena_destroy(arena);
    return ast ? 0 : 1;
}

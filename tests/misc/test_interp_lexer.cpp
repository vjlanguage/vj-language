#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "vj/token.hpp"
#include "vj/ast.hpp"
#include "../parser/llstar_test_helpers.h"
#include "vj/arena.hpp"


int main(void) {
    const char* source = "let msg = \"Hello, ${name}!\";\n";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    if (!arena) {
        fprintf(stderr, "Failed to create arena\n");
        return 1;
    }

    Lexer lexer;
    lexer_init(&lexer, source);

    printf("=== TOKENIZING ===\n");
    Token token;
    do {
        token = lexer_next_token(&lexer);
        printf("%-20s '%.*s'\n",
               token_type_to_string(token.type),
               (int)token.length,
               token.lexeme);
    } while (token.type != TOKEN_EOF && token.type != TOKEN_ERROR);

    // Reset lexer for parsing
    lexer_init(&lexer, source);

    printf("\n=== PARSING ===\n");
    LLStarParser* parser = llstar_parser_create(source, arena);
    ASTProgram const* ast = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));
    if (!ast) {
        fprintf(stderr, "Failed to parse\n");
        arena_destroy(arena);
        return 1;
    }

    printf("Parse successful!\n");
    printf("AST declarations: %zu\n", ast->decl_count);

    arena_destroy(arena);
    return 0;
}

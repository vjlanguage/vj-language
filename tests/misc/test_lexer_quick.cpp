#include <cstdio>
#include <cstring>
#include "vj/token.hpp"
#include "vj/arena.hpp"
extern "C" {
#include "vj/lexer.hpp"
}

int main(void) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    Lexer lexer;
    lexer_init(&lexer, "let x = 42;");
    
    Token tok;
    do {
        tok = lexer_next_token(&lexer);
        if (tok.type == TOKEN_EOF) break;
        printf("Token: type=%d (%s), lexeme='%.*s'\n", 
               tok.type, token_type_to_string(tok.type),
               (int)tok.length, tok.lexeme);
    } while (tok.type != TOKEN_ERROR);
    
    arena_destroy(arena);
    return 0;
}

#include <cstdio>
#include <cstring>
#include "vj/token.hpp"
#include "vj/arena.hpp"
extern "C" {
#include "vj/lexer.hpp"
}

int main(void) {
    Arena* arena = arena_create(1024);
    
    const char* source = "interface Animal { }";
    Lexer lexer;
    lexer_init(&lexer, source);
    
    printf("Tokenizing: %s\n", source);
    printf("Tokens:\n");
    
    Token tok;
    do {
        tok = lexer_next_token(&lexer);
        printf("  Type: %d, Lexeme: %.*s\n", 
               tok.type, (int)tok.length, tok.lexeme);
    } while (tok.type != TOKEN_EOF);
    
    arena_destroy(arena);
    return 0;
}

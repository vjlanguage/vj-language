#include "vj/arena.hpp"
#include "vj/token.hpp"
extern "C" {
#include "vj/lexer.hpp"
}

#include <cstdio>
#include <cstring>


int main(void) {
    const char* const tests[] = {
        "func main() { let x = 42; }",
        "func main() { let x = 1; let y = 2; let z = 3; }",
    };

    for (int i = 0; i < 2; i++) {
        Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
        Lexer lexer;
        lexer_init(&lexer, tests[i]);
        
        int count = 0;
        Token tok;
        do {
            tok = lexer_next_token(&lexer);
            count++;
        } while (tok.type != TOKEN_EOF && tok.type != TOKEN_ERROR);
        
        printf("Test %d: %d tokens - '%s'\n", i+1, count, tests[i]);
        arena_destroy(arena);
    }
    
    return 0;
}

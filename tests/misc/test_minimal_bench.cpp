/**
 * Minimal benchmark test
 */

#include <cstdio>
#include "vj/ast.hpp"
#include "vj/arena.hpp"
#include "vj/vj_grammar.hpp"
extern "C" {
#include "vj/llstar_parser.hpp"
}

int main(void) {
    const char* code = "func main() { }";
    
    printf("Testing LL(*) parser...\n");
    
    for (int i = 0; i < 5; i++) {
        Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
        LLStarParser* parser = llstar_parser_create(code, arena);
        ASTNode const* result = llstar_parse_rule(parser, RULE_PROGRAM);

        if (result && !llstar_has_errors(parser)) {
            printf("  Iteration %d: SUCCESS\n", i);
        } else {
            printf("  Iteration %d: FAILED\n", i);
        }
        
        arena_destroy(arena);
    }
    
    printf("Done!\n");
    return 0;
}

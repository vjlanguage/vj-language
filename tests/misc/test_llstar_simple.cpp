/**
 * Simple test to debug LL(*) parser issue
 */

#include <cstdio>
#include "vj/ast.hpp"
#include "vj/arena.hpp"
#include "vj/vj_grammar.hpp"
extern "C" {
#include "vj/llstar_parser.hpp"
}

int main(void) {
    const char* test1 = "func main() { }";
    const char* test2 = "fn main() { }";
    const char* test3 = "let x = 42;";
    
    printf("Testing LL(*) parser with different inputs:\n\n");
    
    // Test 1: func main() { }
    printf("Test 1: \"%s\"\n", test1);
    Arena* arena1 = arena_create(static_cast<size_t>(1024) * 1024);
    LLStarParser* parser1 = llstar_parser_create(test1, arena1);
    ASTNode const* result1 = llstar_parse_rule(parser1, RULE_PROGRAM);
    if (result1 && !llstar_has_errors(parser1)) {
        printf("  ✓ SUCCESS\n");
    } else {
        printf("  ✗ FAILED\n");
    }
    arena_destroy(arena1);
    
    // Test 2: fn main() { }
    printf("\nTest 2: \"%s\"\n", test2);
    Arena* arena2 = arena_create(static_cast<size_t>(1024) * 1024);
    LLStarParser* parser2 = llstar_parser_create(test2, arena2);
    ASTNode const* result2 = llstar_parse_rule(parser2, RULE_PROGRAM);
    if (result2 && !llstar_has_errors(parser2)) {
        printf("  ✓ SUCCESS\n");
    } else {
        printf("  ✗ FAILED\n");
    }
    arena_destroy(arena2);
    
    // Test 3: let x = 42;
    printf("\nTest 3: \"%s\"\n", test3);
    Arena* arena3 = arena_create(static_cast<size_t>(1024) * 1024);
    LLStarParser* parser3 = llstar_parser_create(test3, arena3);
    ASTNode const* result3 = llstar_parse_rule(parser3, RULE_PROGRAM);
    if (result3 && !llstar_has_errors(parser3)) {
        printf("  ✓ SUCCESS\n");
    } else {
        printf("  ✗ FAILED\n");
    }
    arena_destroy(arena3);
    
    return 0;
}

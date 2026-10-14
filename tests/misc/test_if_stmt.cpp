/**
 * @file test_if_stmt.cpp
 * @brief Debug if statement parsing
 */

#include <cstdio>
#include <cstring>
#include "vj/ast.hpp"
#include "vj/arena.hpp"
#include "vj/vj_grammar.hpp"
extern "C" {
#include "vj/llstar_parser.hpp"
}

int main(void) {
    const char* code = "func main() {\n    if x == 1 {\n        let a = 1;\n    }\n}";
    
    printf("=== Testing If Statement ===\n");
    printf("Code:\n%s\n\n", code);
    
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    LLStarParser* parser = llstar_parser_create(code, arena);
    
    // Enable trace to see what's happening
    llstar_set_trace(parser, true);
    
    printf("Parsing...\n");
    ASTNode const* result = llstar_parse_rule(parser, RULE_PROGRAM);

    printf("\n=== Results ===\n");
    if (result) {
        printf("✓ Parse succeeded\n");
    } else {
        printf("✗ Parse failed\n");
    }
    
    if (llstar_has_errors(parser)) {
        printf("✗ Parser has errors\n");
    } else {
        printf("✓ No parser errors\n");
    }
    
    arena_destroy(arena);
    printf("\nTest complete\n");
    return 0;
}

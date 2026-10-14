/**
 * @file test_debug_predict.cpp
 * @brief Debug test for alternative prediction
 */

#include <cstdio>
#include <cstring>
#include "vj/ast.hpp"
#include "vj/arena.hpp"
extern "C" {
#include "vj/llstar_parser.hpp"
}

int main(void) {
    printf("=================================\n");
    printf("Debug Alternative Prediction\n");
    printf("=================================\n\n");
    
    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    const char* source = "let x = 42;";
    
    // Create parser and enable tracing
    LLStarParser* parser = llstar_parser_create(source, arena);
    llstar_set_trace(parser, true);  // Enable trace output
    
    printf("Parsing: %s\n\n", source);
    
    // Try to parse as a program
    ASTNode const* program = llstar_parse_program(parser);

    printf("\nResult: %p\n", (void*)program);
    printf("Has errors: %s\n", llstar_has_errors(parser) ? "yes" : "no");
    printf("Error count: %d\n", llstar_error_count(parser));
    
    arena_destroy(arena);
    return 0;
}

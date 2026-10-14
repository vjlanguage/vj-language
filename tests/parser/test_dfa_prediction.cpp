/**
 * Test to verify DFA prediction is working
 */

#define VJ_ENABLE_PARSER_STATS
#include "vj/ast.hpp"
#include "vj/arena.hpp"
extern "C" {
#include "vj/llstar_parser.hpp"
}

#include <cstdio>
#include <cassert>


int main(void) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    
    // Simple test cases
    const char* const tests[] = {
        "let x = 42;",            // Variable declaration
        "if (x > 0) { y = 1; }",  // If statement
        "while (true) { }",       // While loop
        "fn foo() { }",           // Function declaration
    };

    printf("Testing DFA Prediction\n");
    printf("======================\n\n");
    
    for (int i = 0; i < 4; i++) {
        printf("Test %d: %s\n", i + 1, tests[i]);
        
        LLStarParser* parser = llstar_parser_create(tests[i], arena);
        assert(parser != nullptr);
        
        // Parse
        ASTNode const* result = llstar_parse_program(parser);

        // Print statistics
        printf("  DFA Predictions: %zu\n", parser->dfa_predictions);
        printf("  DFA Hits: %zu (%.1f%% success rate)\n", 
               parser->dfa_hits,
               parser->dfa_predictions > 0 ? 
               (100.0 * static_cast<double>(parser->dfa_hits) /
                    static_cast<double>(parser->dfa_predictions)) : 0.0);
        printf("  Backtrack Count: %zu\n", parser->backtrack_count);
        printf("  Parse Result: %s\n\n", result ? "SUCCESS" : "FAILED");
        
        // Don't clear arena - it holds the parser
    }
    
    arena_destroy(arena);
    printf("All tests complete!\n");
    return 0;
}

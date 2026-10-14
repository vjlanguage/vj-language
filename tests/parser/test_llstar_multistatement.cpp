/**
 * @file test_llstar_multistatement.cpp
 * @brief Test LL(*) parser with multiple statements to debug Phase 6 issue
 */

#include "test.h"
#include "vj/arena.hpp"
extern "C" {
#include "vj/llstar_parser.hpp"
}

#include <cstdio>

TEST(llstar_parse_single_statement) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    
    const char* source = "let x = 42;";
    
    LLStarParser* parser = llstar_parser_create(source, arena);
    ASSERT(parser != nullptr, "Parser should be created");
    
    // Try parsing as a statement first
    printf("  Trying to parse as statement...\n");
    ASTNode const* stmt = llstar_parse_statement(parser);
    printf("  Statement result: %s, errors: %s\n",
           stmt ? "parsed" : "null",
           llstar_has_errors(parser) ? "yes" : "no");
    
    // Reset parser for program test
    parser = llstar_parser_create(source, arena);
    
    printf("  Trying to parse as program...\n");
    ASTNode const* result = llstar_parse_program(parser);

    if (llstar_has_errors(parser)) {
        printf("  Parse errors:\n");
        // Print errors if available
    }
    
    printf("  Program result: %s, errors: %s\n",
           result ? "parsed" : "null",
           llstar_has_errors(parser) ? "yes" : "no");
    
    // Don't fail the test - we're just debugging
    
    arena_destroy(arena);
}

TEST(llstar_parse_two_statements) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    
    const char* source = "let x = 42;\nlet y = 3.14;";
    
    LLStarParser* parser = llstar_parser_create(source, arena);
    ASSERT(parser != nullptr, "Parser should be created");

    ASTNode const* result = llstar_parse_program(parser);

    if (llstar_has_errors(parser)) {
        printf("Parse errors for two statements:\n");
        // This is where we expect the "Expected EOF but got let" error
    }
    
    // For now, this is expected to fail - documenting the issue
    printf("Two statement test - result: %s, errors: %s\n",
           result ? "parsed" : "null",
           llstar_has_errors(parser) ? "yes" : "no");
    
    arena_destroy(arena);
}

TEST(llstar_parse_three_statements) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    
    const char* source = "let x = 1;\nlet y = 2;\nlet z = 3;";
    
    LLStarParser* parser = llstar_parser_create(source, arena);
    ASSERT(parser != nullptr, "Parser should be created");

    ASTNode const* result = llstar_parse_program(parser);

    printf("Three statement test - result: %s, errors: %s\n",
           result ? "parsed" : "null",
           llstar_has_errors(parser) ? "yes" : "no");
    
    arena_destroy(arena);
}

int main(void) {
    printf("=================================\n");
    printf("LL(*) Multi-Statement Tests\n");
    printf("Phase 6.2 Debugging\n");
    printf("=================================\n\n");
    
    RUN_TEST(llstar_parse_single_statement);
    RUN_TEST(llstar_parse_two_statements);
    RUN_TEST(llstar_parse_three_statements);
    
    printf("\n=================================\n");
    printf("Test Summary\n");
    printf("=================================\n");
    
    return 0;
}
#include "vj/ast.hpp"

/**
 * @file test_minimal_parse.cpp
 * @brief Minimal test to debug LL(*) parser issue
 */

#include <cstdio>
#include <cstdlib>
#include "vj/ast.hpp"
#include "vj/vj_grammar.hpp"
#include "vj/arena.hpp"
extern "C" {
#include "vj/llstar_parser.hpp"
}

int main(void) {
    printf("=================================\n");
    printf("Minimal LL(*) Parse Test\n");
    printf("=================================\n\n");
    
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    
    // Test 1: Empty program
    printf("Test 1: Empty program\n");
    {
        LLStarParser* parser = llstar_parser_create("", arena);
        if (parser) {
            ASTNode const* result = llstar_parse_program(parser);
            printf("  Result: %s\n", result ? "parsed" : "null");
            printf("  Errors: %s\n\n", llstar_has_errors(parser) ? "yes" : "no");
        }
    }
    
    // Test 2: Just return statement (known to work)
    printf("Test 2: Return statement\n");
    {
        LLStarParser* parser = llstar_parser_create("return 42;", arena);
        if (parser) {
            ASTNode const* result = llstar_parse_statement(parser);
            printf("  Statement result: %s\n", result ? "parsed" : "null");
            printf("  Errors: %s\n\n", llstar_has_errors(parser) ? "yes" : "no");
        }
    }
    
    // Test 3: Variable declaration as statement
    printf("Test 3: Variable declaration (statement)\n");
    {
        LLStarParser* parser = llstar_parser_create("let x = 42;", arena);
        if (parser) {
            ASTNode const* result = llstar_parse_statement(parser);
            printf("  Statement result: %s\n", result ? "parsed" : "null");
            printf("  Errors: %s\n\n", llstar_has_errors(parser) ? "yes" : "no");
        }
    }
    
    // Test 4: Try parsing var_decl rule directly
    printf("Test 4: Variable declaration (var_decl rule)\n");
    {
        LLStarParser* parser = llstar_parser_create("let x = 42;", arena);
        if (parser) {
            ASTNode const* result = llstar_parse_rule(parser, RULE_VAR_DECL);
            printf("  Var decl result: %s\n", result ? "parsed" : "null");
            printf("  Errors: %s\n\n", llstar_has_errors(parser) ? "yes" : "no");
        }
    }
    
    // Test 5: Try with full program
    printf("Test 5: Variable declaration (program)\n");
    {
        LLStarParser* parser = llstar_parser_create("let x = 42;", arena);
        if (parser) {
            ASTNode const* result = llstar_parse_program(parser);
            printf("  Program result: %s\n", result ? "parsed" : "null");
            printf("  Errors: %s\n\n", llstar_has_errors(parser) ? "yes" : "no");
        }
    }
    
    arena_destroy(arena);
    
    printf("=================================\n");
    printf("Test Complete\n");
    printf("=================================\n");
    
    return 0;
}

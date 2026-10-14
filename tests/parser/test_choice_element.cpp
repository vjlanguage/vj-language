/**
 * @file test_choice_element.cpp
 * @brief Test ElementType::CHOICE parsing (let|mut)
 */

#include <cstdio>
#include <cstring>
#include "vj/token.hpp"
#include "vj/ast.hpp"
#include "vj/arena.hpp"
#include "vj/vj_grammar.hpp"
extern "C" {
#include "vj/llstar_parser.hpp"
}

int main(void) {
    printf("=================================\n");
    printf("Choice Element Test\n");
    printf("=================================\n\n");
    
    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    
    // Test 1: Parse "let" token
    printf("Test 1: Parsing 'let' token directly\n");
    LLStarParser* parser1 = llstar_parser_create("let", arena);
    bool const matched = llstar_match(parser1, TOKEN_KW_LET);
    printf("  Match result: %s\n", matched ? "SUCCESS" : "FAILED");
    printf("  Errors: %s\n\n", llstar_has_errors(parser1) ? "yes" : "no");
    
    // Test 2: Parse "mut" token
    printf("Test 2: Parsing 'mut' token directly\n");
    LLStarParser* parser2 = llstar_parser_create("mut", arena);
    bool const matched2 = llstar_match(parser2, TOKEN_KW_MUT);
    printf("  Match result: %s\n", matched2 ? "SUCCESS" : "FAILED");
    printf("  Errors: %s\n\n", llstar_has_errors(parser2) ? "yes" : "no");
    
    // Test 3: Try var_decl rule
    printf("Test 3: Parse var_decl with 'let x = 42;'\n");
    LLStarParser* parser3 = llstar_parser_create("let x = 42;", arena);
    llstar_set_trace(parser3, false);
    ASTNode const* result = llstar_parse_rule(parser3, RULE_VAR_DECL);
    printf("  Result: %p\n", (void*)result);
    printf("  Errors: %s\n", llstar_has_errors(parser3) ? "yes" : "no");
    
    arena_destroy(arena);
    return 0;
}

/**
 * Simple test to verify DFA predictions are working
 */

#include "vj/arena.hpp"
#include "vj/parse_state.hpp"
#include "vj/token.hpp"
#include "vj/vj_grammar.hpp"
extern "C" {
#include "vj/llstar_parser.hpp"
#include "vj/lexer.hpp"
#include "vj/token_stream.hpp"
}

#include <cstdio>
#include <cstring>


static void test_func_decl_prediction(void) {
    printf("\n=== Testing RULE_FUNC_DECL prediction ===\n");
    
    // Test case 1: func keyword
    const char* code1 = "func main() {}";
    printf("\nTest 1: '%s'\n", code1);
    
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    Lexer lexer;
    lexer_init(&lexer, code1);
    LLStarParser* parser = llstar_parser_create_from_lexer(&lexer, arena);
    llstar_set_trace(parser, true);  // Enable tracing
    
    // Create FUNC_DECL decision
    DecisionState decision = {
        .decision_number = 0,
        .alternative_count = 1,
        .rule_id = RULE_FUNC_DECL,
        .prediction_count = 0,
        .conflict_count = 0,
        .max_lookahead_used = 0
    };
    
    // Test prediction
    int result = llstar_adaptive_predict(parser, &decision);
    printf("Prediction result: %d (expected: 0)\n", result);
    printf("Current token: %s\n",
           token_type_to_string(token_stream_current(parser->state->stream)->type));
    
    arena_destroy(arena);
    
    // Test case 2: pub func keyword
    const char* code2 = "pub func test() {}";
    printf("\nTest 2: '%s'\n", code2);
    
    arena = arena_create(static_cast<size_t>(1024) * 1024);
    lexer_init(&lexer, code2);
    parser = llstar_parser_create_from_lexer(&lexer, arena);
    llstar_set_trace(parser, true);
    
    decision.rule_id = RULE_FUNC_DECL;
    decision.alternative_count = 1;
    
    result = llstar_adaptive_predict(parser, &decision);
    printf("Prediction result: %d (expected: 0)\n", result);
    printf("Current token: %s\n",
           token_type_to_string(token_stream_current(parser->state->stream)->type));
    
    arena_destroy(arena);
}

static void test_var_decl_prediction(void) {
    printf("\n=== Testing RULE_VAR_DECL prediction ===\n");
    
    const char* code = "let x = 42;";
    printf("\nTest: '%s'\n", code);
    
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    Lexer lexer;
    lexer_init(&lexer, code);
    LLStarParser* parser = llstar_parser_create_from_lexer(&lexer, arena);
    llstar_set_trace(parser, true);
    
    DecisionState decision = {
        .decision_number = 0,
        .alternative_count = 1,
        .rule_id = RULE_VAR_DECL,
        .prediction_count = 0,
        .conflict_count = 0,
        .max_lookahead_used = 0
    };

    int const result = llstar_adaptive_predict(parser, &decision);
    printf("Prediction result: %d (expected: 0)\n", result);
    printf("Current token: %s\n",
           token_type_to_string(token_stream_current(parser->state->stream)->type));
    
    arena_destroy(arena);
}

static void test_statement_prediction(void) {
    printf("\n=== Testing RULE_STATEMENT prediction ===\n");

    const char* const tests[] = {"let x = 1;",
                                       "func foo() {}",
                                       "if x > 0 {}",
                                       "while x < 10 {}",
                                       "for (let i = 0; i < 10; i = i + 1) {}",
                                       "return 42;",
                                       "{ let x = 1; }"};

    for (int i = 0; i < 7; i++) {
        printf("\nTest %d: '%s'\n", i + 1, tests[i]);
        
        Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
        Lexer lexer;
        lexer_init(&lexer, tests[i]);
        LLStarParser* parser = llstar_parser_create_from_lexer(&lexer, arena);
        
        DecisionState decision = {
            .decision_number = 0,
            .alternative_count = 10,  // Statement has many alternatives
            .rule_id = RULE_STATEMENT,
            .prediction_count = 0,
            .conflict_count = 0,
            .max_lookahead_used = 0
        };

        int const result = llstar_adaptive_predict(parser, &decision);
        printf("Prediction result: %d, Current token: %s\n", 
               result, token_type_to_string(token_stream_current(parser->state->stream)->type));
        
        arena_destroy(arena);
    }
}

int main(void) {
    printf("====================================\n");
    printf("DFA Prediction Unit Tests\n");
    printf("====================================\n");
    
    test_func_decl_prediction();
    test_var_decl_prediction();
    test_statement_prediction();
    
    printf("\n====================================\n");
    printf("All tests complete!\n");
    printf("====================================\n");
    
    return 0;
}

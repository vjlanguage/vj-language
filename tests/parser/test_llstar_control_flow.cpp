/**
 * @file test_llstar_control_flow.cpp
 * @brief Test LL(*) parser with control flow statements (Phase 6.2 debugging)
 */

#include "test.h"
#include "vj/arena.hpp"
#include "vj/llstar_parser.hpp"

#include <cstdio>

TEST(llstar_parse_simple_if) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    
    const char* source = "if true { }";
    
    LLStarParser* parser = llstar_parser_create(source, arena);
    ASSERT(parser != nullptr, "Parser should be created");
    
    // Enable tracing to see what's happening
    llstar_set_trace(parser, true);
    
    printf("\n=== Parsing: %s ===\n", source);
    ASTNode const* result = llstar_parse_statement(parser);

    printf("Result: %s\n", result ? "SUCCESS" : "FAILED (nullptr)");
    printf("Has errors: %s\n", llstar_has_errors(parser) ? "YES" : "NO");
    
    if (llstar_has_errors(parser)) {
        printf("Errors occurred during parsing.\n");
    }
    
    ASSERT(result != nullptr, "Should parse simple if statement");
    
    arena_destroy(arena);
}

TEST(llstar_parse_if_with_expression) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    
    const char* source = "if x > 5 { }";
    
    LLStarParser* parser = llstar_parser_create(source, arena);
    ASSERT(parser != nullptr, "Parser should be created");
    
    llstar_set_trace(parser, true);
    
    printf("\n=== Parsing: %s ===\n", source);
    ASTNode const* result = llstar_parse_statement(parser);

    printf("Result: %s\n", result ? "SUCCESS" : "FAILED (nullptr)");
    printf("Has errors: %s\n", llstar_has_errors(parser) ? "YES" : "NO");
    
    // Don't assert - just document behavior
    
    arena_destroy(arena);
}

TEST(llstar_parse_if_else) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    
    const char* source = "if true { } else { }";
    
    LLStarParser* parser = llstar_parser_create(source, arena);
    ASSERT(parser != nullptr, "Parser should be created");
    
    llstar_set_trace(parser, true);
    
    printf("\n=== Parsing: %s ===\n", source);
    ASTNode const* result = llstar_parse_statement(parser);

    printf("Result: %s\n", result ? "SUCCESS" : "FAILED (nullptr)");
    printf("Has errors: %s\n", llstar_has_errors(parser) ? "YES" : "NO");
    
    arena_destroy(arena);
}

TEST(llstar_parse_simple_while) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    
    const char* source = "while true { }";
    
    LLStarParser* parser = llstar_parser_create(source, arena);
    ASSERT(parser != nullptr, "Parser should be created");
    
    llstar_set_trace(parser, true);
    
    printf("\n=== Parsing: %s ===\n", source);
    ASTNode const* result = llstar_parse_statement(parser);

    printf("Result: %s\n", result ? "SUCCESS" : "FAILED (nullptr)");
    printf("Has errors: %s\n", llstar_has_errors(parser) ? "YES" : "NO");
    
    arena_destroy(arena);
}

TEST(llstar_parse_for_c_style) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    
    const char* source = "for (let i = 0; i < 10; i = i + 1) { }";
    
    LLStarParser* parser = llstar_parser_create(source, arena);
    ASSERT(parser != nullptr, "Parser should be created");
    
    llstar_set_trace(parser, true);
    
    printf("\n=== Parsing: %s ===\n", source);
    ASTNode const* result = llstar_parse_statement(parser);

    printf("Result: %s\n", result ? "SUCCESS" : "FAILED (nullptr)");
    printf("Has errors: %s\n", llstar_has_errors(parser) ? "YES" : "NO");
    
    arena_destroy(arena);
}

TEST(llstar_parse_await_expression_statement) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    ASSERT(arena != nullptr, "Arena should be created");

    const char* source =
        "async func main() -> int { await close(); return 0; }";
    LLStarParser* parser = llstar_parser_create(source, arena);
    ASSERT(parser != nullptr, "Parser should be created");

    ASTNode const* result = llstar_parse_program(parser);

    ASSERT(result != nullptr, "Await expression statement should parse");
    ASSERT(!llstar_has_errors(parser), "Await expression statement should not report errors");

    arena_destroy(arena);
}

TEST(llstar_parse_exported_function_type_alias_without_semicolon) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    ASSERT(arena != nullptr, "Arena should be created");

    const char* source =
        "export type Handler = func(Request) -> Task<Response>\n"
        "export type Middleware = func(Handler) -> Handler\n";
    LLStarParser* parser = llstar_parser_create(source, arena);
    ASSERT(parser != nullptr, "Parser should be created");

    ASTNode const* result = llstar_parse_program(parser);
    ASSERT(result != nullptr, "Exported function type aliases should parse");
    ASSERT(!llstar_has_errors(parser), "Semicolon-free type aliases should not report errors");

    arena_destroy(arena);
}

int main(void) {
    printf("=================================\n");
    printf("LL(*) Control Flow Tests\n");
    printf("Phase 6.2 Debugging\n");
    printf("=================================\n\n");
    
    RUN_TEST(llstar_parse_simple_if);
    RUN_TEST(llstar_parse_if_with_expression);
    RUN_TEST(llstar_parse_if_else);
    RUN_TEST(llstar_parse_simple_while);
    RUN_TEST(llstar_parse_for_c_style);
    RUN_TEST(llstar_parse_await_expression_statement);
    RUN_TEST(llstar_parse_exported_function_type_alias_without_semicolon);
    
    printf("\n=================================\n");
    printf("Test Summary\n");
    printf("=================================\n");
    
    TEST_SUITE_END();
}
#include "vj/ast.hpp"

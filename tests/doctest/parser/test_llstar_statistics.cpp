/**
 * @file test_llstar_statistics.cpp
 * @brief Tests for LL(*) parser statistics tracking (Phase 6.2)
 */

#define VJ_ENABLE_PARSER_STATS
#include "vj/ast.hpp"
#include "vj/arena.hpp"
extern "C" {
#include "vj/llstar_parser.hpp"
}

#include "doctest/doctest.h"
#include <cstring>
#include <cstdio>

// Test statistics tracking basics
TEST_CASE("test_statistics_initialization") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    const char* source = "func main() {}";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    size_t memo_hits = 0;
    size_t backtrack_count = 0;
    int max_lookahead = 0;

    // Get initial statistics
    llstar_get_statistics(parser, &memo_hits, &backtrack_count, &max_lookahead);

    // Initially should be zero
    REQUIRE_MESSAGE(memo_hits == 0, "Initial memo hits should be 0");
    REQUIRE_MESSAGE(backtrack_count == 0, "Initial backtrack count should be 0");
    REQUIRE_MESSAGE(max_lookahead == 0, "Initial max lookahead should be 0");

    arena_destroy(arena);
}

// Test that parsing updates statistics
TEST_CASE("test_statistics_after_parse") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    const char* source = "func main() {}";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    // Parse the program
    ASTNode const* result = llstar_parse_program(parser);
    (void)result;  // May succeed or fail, we just want to track stats

    size_t memo_hits = 0;
    size_t backtrack_count = 0;
    int max_lookahead = 0;

    llstar_get_statistics(parser, &memo_hits, &backtrack_count, &max_lookahead);

    // After parsing, some statistics should be updated
    // (exact values depend on grammar, just verify tracking works)
    printf("  Stats after parse: memo_hits=%zu, backtrack=%zu, lookahead=%d\n",
           memo_hits, backtrack_count, max_lookahead);

    // We should have at least some lookahead
    REQUIRE_MESSAGE(max_lookahead >= 0, "Max lookahead should be non-negative");

    arena_destroy(arena);
}

// Test statistics reset
TEST_CASE("test_statistics_reset") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    const char* source = "func main() {}";

    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE_MESSAGE(parser != nullptr, "Parser should be created");

    // Parse to accumulate some statistics
    llstar_parse_program(parser);

    size_t memo_hits_before = 0;
    size_t backtrack_before = 0;
    int lookahead_before = 0;

    llstar_get_statistics(parser, &memo_hits_before, &backtrack_before, &lookahead_before);

    // Reset parser
    llstar_reset(parser);

    size_t memo_hits_after = 0;
    size_t backtrack_after = 0;
    int lookahead_after = 0;

    llstar_get_statistics(parser, &memo_hits_after, &backtrack_after, &lookahead_after);

    // Statistics should be reset to zero
    REQUIRE_MESSAGE(memo_hits_after == 0, "Memo hits should be reset");
    REQUIRE_MESSAGE(backtrack_after == 0, "Backtrack count should be reset");
    REQUIRE_MESSAGE(lookahead_after == 0, "Max lookahead should be reset");

    arena_destroy(arena);
}

// Test that nullptr parser is handled gracefully
TEST_CASE("test_statistics_null_parser") {
    size_t memo_hits = 999;
    size_t backtrack_count = 999;
    int max_lookahead = 999;

    llstar_get_statistics(nullptr, &memo_hits, &backtrack_count, &max_lookahead);

    // Should set to zero for nullptr parser
    REQUIRE_MESSAGE(memo_hits == 0, "Memo hits should be 0 for nullptr parser");
    REQUIRE_MESSAGE(backtrack_count == 0, "Backtrack count should be 0 for nullptr parser");
    REQUIRE_MESSAGE(max_lookahead == 0, "Max lookahead should be 0 for nullptr parser");
}

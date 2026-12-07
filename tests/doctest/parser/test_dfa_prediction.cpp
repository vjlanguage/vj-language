#include "doctest/doctest.h"

#include "vj/llstar_parser.hpp"

static void check_dfa_prediction(const char* source) {
    Arena* arena = arena_create(1024U * 1024U);
    REQUIRE(arena != nullptr);
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE(parser != nullptr);

    ASTNode const* program = llstar_parse_program(parser);
    size_t memoization_hits = 0;
    size_t backtrack_count = 0;
    int max_lookahead = 0;
    llstar_get_statistics(parser, &memoization_hits, &backtrack_count, &max_lookahead);
    INFO("memoization hits: " << memoization_hits);
    INFO("backtrack count: " << backtrack_count);
    INFO("maximum lookahead: " << max_lookahead);
    REQUIRE(program != nullptr);
    CHECK_FALSE(llstar_has_errors(parser));

    llstar_parser_destroy(parser);
    arena_destroy(arena);
}

TEST_CASE("stats-enabled parser accepts a variable declaration") {
    check_dfa_prediction("let x = 42;");
}

TEST_CASE("stats-enabled parser accepts an if statement") {
    check_dfa_prediction("if (x > 0) { y = 1; }");
}

TEST_CASE("stats-enabled parser accepts a while loop") {
    check_dfa_prediction("while (true) { }");
}

TEST_CASE("stats-enabled parser accepts a function declaration") {
    check_dfa_prediction("fn foo() { }");
}

static void check_legacy_dfa_smoke_source(const char* source) {
    Arena* arena = arena_create(1024U * 1024U);
    REQUIRE(arena != nullptr);
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE(parser != nullptr);

    ASTNode const* program = llstar_parse_program(parser);
    REQUIRE(program != nullptr);
    CHECK_FALSE(llstar_has_errors(parser));

    llstar_parser_destroy(parser);
    arena_destroy(arena);
}

TEST_CASE("DFA smoke parses a function declaration") {
    check_legacy_dfa_smoke_source("func main() {}");
}

TEST_CASE("DFA smoke parses a public function declaration") {
    check_legacy_dfa_smoke_source("pub func test() {}");
}

TEST_CASE("DFA smoke parses a variable declaration") {
    check_legacy_dfa_smoke_source("let x = 1;");
}

TEST_CASE("DFA smoke parses an if statement") {
    check_legacy_dfa_smoke_source("if x > 0 {}");
}

TEST_CASE("DFA smoke parses a while loop") {
    check_legacy_dfa_smoke_source("while x < 10 {}");
}

TEST_CASE("DFA smoke parses a C-style for loop") {
    check_legacy_dfa_smoke_source("for (let i = 0; i < 10; i = i + 1) {}");
}

TEST_CASE("DFA smoke parses a return statement") {
    check_legacy_dfa_smoke_source("func main() { return 42; }");
}

TEST_CASE("DFA smoke parses a nested block") {
    check_legacy_dfa_smoke_source("{ let x = 1; }");
}

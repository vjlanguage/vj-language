#include "doctest/doctest.h"

#include "vj/llstar_parser.hpp"

TEST_CASE("choice element matches let keyword") {
    Arena* arena = arena_create(4U * 1024U * 1024U);
    REQUIRE(arena != nullptr);
    LLStarParser* parser = llstar_parser_create("let", arena);
    REQUIRE(parser != nullptr);

    CHECK(llstar_match(parser, TOKEN_KW_LET));
    CHECK_FALSE(llstar_has_errors(parser));

    llstar_parser_destroy(parser);
    arena_destroy(arena);
}

TEST_CASE("choice element matches mut keyword") {
    Arena* arena = arena_create(4U * 1024U * 1024U);
    REQUIRE(arena != nullptr);
    LLStarParser* parser = llstar_parser_create("mut", arena);
    REQUIRE(parser != nullptr);

    CHECK(llstar_match(parser, TOKEN_KW_MUT));
    CHECK_FALSE(llstar_has_errors(parser));

    llstar_parser_destroy(parser);
    arena_destroy(arena);
}

TEST_CASE("choice element parses let variable declaration") {
    Arena* arena = arena_create(4U * 1024U * 1024U);
    REQUIRE(arena != nullptr);
    LLStarParser* parser = llstar_parser_create("let x = 42;", arena);
    REQUIRE(parser != nullptr);
    llstar_set_trace(parser, false);

    CHECK(llstar_parse_rule(parser, RULE_VAR_DECL) != nullptr);
    CHECK_FALSE(llstar_has_errors(parser));

    llstar_parser_destroy(parser);
    arena_destroy(arena);
}

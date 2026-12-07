#include "doctest/doctest.h"

#include "vj/llstar_parser.hpp"

TEST_CASE("minimal parser accepts an empty program") {
    Arena* arena = arena_create(1024U * 1024U);
    REQUIRE(arena != nullptr);
    LLStarParser* parser = llstar_parser_create("", arena);
    REQUIRE(parser != nullptr);

    CHECK(llstar_parse_program(parser) != nullptr);
    CHECK_FALSE(llstar_has_errors(parser));

    llstar_parser_destroy(parser);
    arena_destroy(arena);
}

TEST_CASE("minimal parser accepts a return statement") {
    Arena* arena = arena_create(1024U * 1024U);
    REQUIRE(arena != nullptr);
    LLStarParser* parser = llstar_parser_create("func main() { return 42; }", arena);
    REQUIRE(parser != nullptr);

    CHECK(llstar_parse_program(parser) != nullptr);
    CHECK_FALSE(llstar_has_errors(parser));

    llstar_parser_destroy(parser);
    arena_destroy(arena);
}

TEST_CASE("minimal parser accepts a variable declaration statement") {
    Arena* arena = arena_create(1024U * 1024U);
    REQUIRE(arena != nullptr);
    LLStarParser* parser = llstar_parser_create("let x = 42;", arena);
    REQUIRE(parser != nullptr);

    CHECK(llstar_parse_statement(parser) != nullptr);
    CHECK_FALSE(llstar_has_errors(parser));

    llstar_parser_destroy(parser);
    arena_destroy(arena);
}

TEST_CASE("minimal parser accepts a variable declaration rule") {
    Arena* arena = arena_create(1024U * 1024U);
    REQUIRE(arena != nullptr);
    LLStarParser* parser = llstar_parser_create("let x = 42;", arena);
    REQUIRE(parser != nullptr);

    CHECK(llstar_parse_rule(parser, RULE_VAR_DECL) != nullptr);
    CHECK_FALSE(llstar_has_errors(parser));

    llstar_parser_destroy(parser);
    arena_destroy(arena);
}

TEST_CASE("minimal parser accepts a variable declaration program") {
    Arena* arena = arena_create(1024U * 1024U);
    REQUIRE(arena != nullptr);
    LLStarParser* parser = llstar_parser_create("let x = 42;", arena);
    REQUIRE(parser != nullptr);

    CHECK(llstar_parse_program(parser) != nullptr);
    CHECK_FALSE(llstar_has_errors(parser));

    llstar_parser_destroy(parser);
    arena_destroy(arena);
}

TEST_CASE("minimal parser accepts fn syntax smoke input") {
    Arena* arena = arena_create(1024U * 1024U);
    REQUIRE(arena != nullptr);
    LLStarParser* parser = llstar_parser_create("fn main() { }", arena);
    REQUIRE(parser != nullptr);

    CHECK(llstar_parse_program(parser) != nullptr);
    CHECK_FALSE(llstar_has_errors(parser));

    llstar_parser_destroy(parser);
    arena_destroy(arena);
}

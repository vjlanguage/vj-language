#include "doctest/doctest.h"

#include "vj/llstar_parser.hpp"

TEST_CASE("LL star alternative prediction parses variable declaration") {
    Arena* arena = arena_create(4U * 1024U * 1024U);
    REQUIRE(arena != nullptr);
    LLStarParser* parser = llstar_parser_create("let x = 42;", arena);
    REQUIRE(parser != nullptr);
    llstar_set_trace(parser, true);

    ASTNode const* program = llstar_parse_program(parser);
    REQUIRE(program != nullptr);
    CHECK_FALSE(llstar_has_errors(parser));
    CHECK(llstar_error_count(parser) == 0);

    llstar_parser_destroy(parser);
    arena_destroy(arena);
}

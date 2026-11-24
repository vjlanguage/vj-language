#include "doctest/doctest.h"

#include "vj/arena.hpp"
#include "vj/llstar_parser.hpp"

#include <memory>

TEST_CASE("if statement parses in a function body") {
    constexpr const char* source =
        "func main() {\n"
        "    if x == 1 {\n"
        "        let a = 1;\n"
        "    }\n"
        "}";
    std::unique_ptr<Arena, decltype(&arena_destroy)> arena(arena_create(1024U * 1024U), arena_destroy);
    REQUIRE(arena);
    std::unique_ptr<LLStarParser, decltype(&llstar_parser_destroy)> parser(
        llstar_parser_create(source, arena.get()), llstar_parser_destroy);
    REQUIRE(parser);

    llstar_set_trace(parser.get(), true);
    CHECK(llstar_parse_rule(parser.get(), RULE_PROGRAM) != nullptr);
    CHECK_FALSE(llstar_has_errors(parser.get()));
}

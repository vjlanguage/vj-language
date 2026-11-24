#include "doctest/doctest.h"
#include "vj/arena.hpp"
#include "vj/ast.hpp"
extern "C" {
#include "vj/llstar_parser.hpp"
}

TEST_CASE("minimal_bench_repeatedly_parses_function") {
    constexpr char source[] = "func main() { }";

    for (int iteration = 0; iteration < 5; ++iteration) {
        Arena arena;
        arena_init(&arena, 1024 * 1024);
        LLStarParser* parser = llstar_parser_create(source, &arena);
        REQUIRE(parser != nullptr);

        ASTNode const* result = llstar_parse_rule(parser, RULE_PROGRAM);
        REQUIRE(result != nullptr);
        REQUIRE_FALSE(llstar_has_errors(parser));
        arena_destroy_contents(&arena);
    }
}

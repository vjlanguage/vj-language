#include "doctest/doctest.h"

#include "vj/arena.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/type.hpp"
#include "parser/llstar_test_helpers.h"

namespace {

bool semantic_accepts(const char* source) {
    Arena* arena = arena_create(64 * 1024);
    REQUIRE(arena != nullptr);
    LLStarParser* parser = llstar_parser_create(source, arena);
    REQUIRE(parser != nullptr);
    ASTProgram* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));
    const bool parsed = program != nullptr && !llstar_has_errors(parser);
    llstar_parser_destroy(parser);
    REQUIRE(parsed);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    REQUIRE(types != nullptr);
    REQUIRE(type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    REQUIRE(analyzer != nullptr);
    REQUIRE(semantic_register_builtins(analyzer));
    const bool accepted = semantic_analyze(analyzer, program) && !analyzer->has_errors;
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return accepted;
}

} // namespace

TEST_CASE("workflow reduce enforces mapped element types") {
    constexpr char valid[] =
        "activity mapInt(value: any) -> int effect external;\n"
        "activity mergeInt(left: int, right: int) -> int effect local { return left; }\n"
        "func release() {\n"
        "  map item in records as values:\n"
        "    mapInt(item);\n"
        "  reduce values with mergeInt as total;\n"
        "}\n";
    constexpr char parameter_mismatch[] =
        "activity mapInt(value: any) -> int effect external;\n"
        "activity mergeFloat(left: float, right: float) -> float effect local { return left; }\n"
        "func release() {\n"
        "  map item in records as values:\n"
        "    mapInt(item);\n"
        "  reduce values with mergeFloat as total;\n"
        "}\n";
    constexpr char result_mismatch[] =
        "activity mapInt(value: any) -> int effect external;\n"
        "activity mergeIntToFloat(left: int, right: int) -> float effect local { return 1.0; }\n"
        "func release() {\n"
        "  map item in records as values:\n"
        "    mapInt(item);\n"
        "  reduce values with mergeIntToFloat as total;\n"
        "}\n";
    constexpr char schema_mismatch[] =
        "struct Payload { value: int, }\n"
        "activity mapPayload(value: any) -> Payload effect external;\n"
        "activity mergeObject(left: object, right: object) -> object effect local { return left; }\n"
        "func release() {\n"
        "  map item in records as values:\n"
        "    mapPayload(item);\n"
        "  reduce values with mergeObject as total;\n"
        "}\n";
    constexpr char non_map_collection[] =
        "activity mergeInt(left: int, right: int) -> int effect local { return left; }\n"
        "func release() {\n"
        "  input values: [int];\n"
        "  reduce values with mergeInt as total;\n"
        "}\n";

    CHECK(semantic_accepts(valid));
    CHECK_FALSE(semantic_accepts(parameter_mismatch));
    CHECK_FALSE(semantic_accepts(result_mismatch));
    CHECK_FALSE(semantic_accepts(schema_mismatch));
    CHECK_FALSE(semantic_accepts(non_map_collection));
}

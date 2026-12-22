#include "vj/arena.hpp"
#include "vj/ast_visualizer.hpp"
#include "vj/parser/parser_session.hpp"
#include "vj/preprocessor.hpp"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>

int main(int argc, char** argv) {
    const auto mode = argc == 4 ? std::string_view(argv[2]) : std::string_view{};
    if (argc != 4 || std::string_view(argv[1]) != "dump" ||
        (mode != "--ast" && mode != "--ast-json")) {
        std::fputs("Usage: vj-ast dump --ast|--ast-json <file.vj>\n", stderr);
        return 2;
    }
    std::ifstream input(argv[3], std::ios::binary);
    if (!input) {
        std::fprintf(stderr, "Cannot read %s\n", argv[3]);
        return 1;
    }
    const std::string source((std::istreambuf_iterator<char>(input)), {});
    Arena* arena = arena_create(1024 * 1024);
    if (!arena) return 1;
    auto* preprocessor = preprocessor_create(arena);
    if (preprocessor) preprocessor_add_predefined_macros(preprocessor, argv[3]);
    auto* parser = preprocessor
        ? vj::parser::ParserSession::create(source.c_str(), arena, preprocessor)
        : nullptr;
    ASTProgram* program = parser ? parser->parse_program() : nullptr;
    const bool valid = program && !parser->has_errors();
    if (valid && mode == "--ast-json") ast_print_json(program);
    if (parser) vj::parser::ParserSession::destroy(parser);
    if (preprocessor) preprocessor_destroy(preprocessor);
    arena_destroy(arena);
    return valid ? 0 : 1;
}

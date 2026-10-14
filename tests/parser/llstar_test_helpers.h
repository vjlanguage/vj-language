#pragma once

#include "vj/arena.hpp"
#include "vj/ast.hpp"
#include "vj/llstar_parser.hpp"

static inline ASTProgram* test_parse_program_llstar(const char* source, Arena* arena,
                                                    bool* had_error = nullptr) {
    LLStarParser* parser = llstar_parser_create(source, arena);
    if (!parser) {
        if (had_error) *had_error = true;
        return nullptr;
    }
    ASTProgram* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));
    if (had_error) *had_error = llstar_has_errors(parser);
    llstar_parser_destroy(parser);
    return program;
}

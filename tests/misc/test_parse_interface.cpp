#include <cstdio>
#include "vj/ast.hpp"
#include "../parser/llstar_test_helpers.h"
#include "vj/arena.hpp"


int main(void) {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);

    const char* source = "interface Animal { }";


    LLStarParser* parser = llstar_parser_create(source, arena);

    ASTProgram const* program = llstar_parse_program(parser);

    if (program) {
        printf("Parsed successfully!\n");
        printf("Declaration count: %zu\n", program->decl_count);
        for (size_t i = 0; i < program->decl_count; i++) {
            printf("  Decl %zu: type=%d\n", i, program->declarations[i]->type);
        }
    } else {
        printf("Parse failed\n");
    }

    arena_destroy(arena);
    return 0;
}

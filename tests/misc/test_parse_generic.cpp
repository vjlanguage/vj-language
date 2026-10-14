#include <cstdio>
#include "vj/ast.hpp"
#include "../parser/llstar_test_helpers.h"
#include "vj/arena.hpp"

int main(void) {
    const char* source =
        "interface Collection<T> {\n"
        "    func get(index: int) -> T;\n"
        "}";

    printf("Source:\n%s\n\n", source);

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    if (!arena) {
        printf("Failed to create arena\n");
        return 1;
    }

    LLStarParser* parser = llstar_parser_create(source, arena);

    printf("Parsing...\n");
    fflush(stdout);

    ASTProgram const* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));

    printf("Done parsing! program=%p\n", (void*)program);

    if (program) {
        printf("decl_count=%zu\n", program->decl_count);
    }

    arena_destroy(arena);
    return 0;
}

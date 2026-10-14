#include <cstdio>
#include "vj/ast.hpp"
using enum ASTStmtType;
#include "vj/arena.hpp"
extern "C" {
#include "../parser/llstar_test_helpers.h"
}


int main() {
    const char* source = "for (mut i = 0; i < 10; i++) { println(i); }";

    Arena* arena = arena_create(4096);
    LLStarParser* parser = llstar_parser_create(source, arena);
    ASTProgram const* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));

    if (llstar_has_errors(parser)) {
        printf("Parse error occurred (error count: %zu)\n", parser.error_count);
        // Try to continue anyway to see what was parsed
    }

    if (program && program->stmt_count > 0) {
        ASTStmt const* stmt = program->statements[0];
        printf("Statement type: %d (STMT_FOR=%d)\n", stmt->type, STMT_FOR);
        if (stmt->type == STMT_FOR) {
            printf("SUCCESS: Parsed C-style for loop correctly\n");
            printf("  Init: %p\n", (void*)stmt->as.for_stmt.init);
            printf("  Condition: %p\n", (void*)stmt->as.for_stmt.condition);
            printf("  Increment: %p\n", (void*)stmt->as.for_stmt.increment);
        } else {
            printf("ERROR: Got statement type %d instead of STMT_FOR\n", stmt->type);
        }
    } else {
        printf("ERROR: No statements parsed\n");
    }

    arena_destroy(arena);
    return 0;
}
#include "vj/ast.hpp"

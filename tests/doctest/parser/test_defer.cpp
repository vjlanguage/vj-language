#include <memory>

#include "doctest/doctest.h"
#include "vj/arena.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
using enum ASTStmtType;

extern "C" {
#include "parser/llstar_test_helpers.h"
}

namespace {

using ArenaOwner = std::unique_ptr<Arena, decltype(&arena_destroy)>;

ASTProgram* parse_source(const char* source, Arena* arena, bool* had_error) {
    return test_parse_program_llstar(source, arena, had_error);
}

}  // namespace

TEST_CASE("defer statement parses in a function body") {
    constexpr const char* source = "func test() { defer print(42); }";
    ArenaOwner arena(arena_create(4096), arena_destroy);
    REQUIRE(arena != nullptr);
    bool had_error = false;

    const ASTProgram* program = parse_source(source, arena.get(), &had_error);
    REQUIRE_FALSE(had_error);
    REQUIRE(program != nullptr);
    REQUIRE(program->decl_count == 1);

    const ASTDecl* declaration = program->declarations[0];
    REQUIRE(declaration->type == DECL_FUNCTION);
    const ASTStmt* body = declaration->as.func.body;
    REQUIRE(body != nullptr);
    REQUIRE(body->type == STMT_BLOCK);
    REQUIRE(body->as.block.count == 1);
    const ASTStmt* defer_statement = body->as.block.statements[0];
    REQUIRE(defer_statement->type == STMT_DEFER);
    REQUIRE(defer_statement->as.defer_stmt.stmt != nullptr);
}

TEST_CASE("defer statement accepts a block body") {
    constexpr const char* source =
        "func test() {\n"
        "    defer {\n"
        "        print(1);\n"
        "        print(2);\n"
        "    }\n"
        "}";
    ArenaOwner arena(arena_create(4096), arena_destroy);
    REQUIRE(arena != nullptr);
    bool had_error = false;

    const ASTProgram* program = parse_source(source, arena.get(), &had_error);
    REQUIRE_FALSE(had_error);
    REQUIRE(program != nullptr);
    REQUIRE(program->decl_count == 1);
    const ASTStmt* body = program->declarations[0]->as.func.body;
    REQUIRE(body->as.block.count == 1);
    const ASTStmt* defer_statement = body->as.block.statements[0];
    REQUIRE(defer_statement->type == STMT_DEFER);
    REQUIRE(defer_statement->as.defer_stmt.stmt->type == STMT_BLOCK);
    REQUIRE(defer_statement->as.defer_stmt.stmt->as.block.count == 2);
}

TEST_CASE("multiple defer statements remain in source order") {
    constexpr const char* source =
        "func test() {\n"
        "    defer print(1);\n"
        "    defer print(2);\n"
        "    defer print(3);\n"
        "}";
    ArenaOwner arena(arena_create(4096), arena_destroy);
    REQUIRE(arena != nullptr);
    bool had_error = false;

    const ASTProgram* program = parse_source(source, arena.get(), &had_error);
    REQUIRE_FALSE(had_error);
    REQUIRE(program != nullptr);
    REQUIRE(program->decl_count == 1);
    const ASTStmt* body = program->declarations[0]->as.func.body;
    REQUIRE(body->as.block.count == 3);
    for (size_t i = 0; i < 3; ++i) {
        REQUIRE(body->as.block.statements[i]->type == STMT_DEFER);
    }
}

TEST_CASE("defer statement can precede a return") {
    constexpr const char* source =
        "func test() {\n"
        "    defer print(\"cleanup\");\n"
        "    return 42;\n"
        "}";
    ArenaOwner arena(arena_create(4096), arena_destroy);
    REQUIRE(arena != nullptr);
    bool had_error = false;

    const ASTProgram* program = parse_source(source, arena.get(), &had_error);
    REQUIRE_FALSE(had_error);
    REQUIRE(program != nullptr);
    REQUIRE(program->decl_count == 1);
    const ASTStmt* body = program->declarations[0]->as.func.body;
    REQUIRE(body->as.block.count == 2);
    REQUIRE(body->as.block.statements[0]->type == STMT_DEFER);
    REQUIRE(body->as.block.statements[1]->type == STMT_RETURN);
}

TEST_CASE("defer statements are nested in their lexical scopes") {
    constexpr const char* source =
        "func test() {\n"
        "    defer print(1);\n"
        "    {\n"
        "        defer print(2);\n"
        "    }\n"
        "    defer print(3);\n"
        "}";
    ArenaOwner arena(arena_create(4096), arena_destroy);
    REQUIRE(arena != nullptr);
    bool had_error = false;

    const ASTProgram* program = parse_source(source, arena.get(), &had_error);
    REQUIRE_FALSE(had_error);
    REQUIRE(program != nullptr);
    REQUIRE(program->decl_count == 1);
    const ASTStmt* body = program->declarations[0]->as.func.body;
    REQUIRE(body->as.block.count == 3);
    REQUIRE(body->as.block.statements[0]->type == STMT_DEFER);
    REQUIRE(body->as.block.statements[2]->type == STMT_DEFER);
    REQUIRE(body->as.block.statements[1]->type == STMT_BLOCK);
    const ASTStmt* inner_block = body->as.block.statements[1];
    REQUIRE(inner_block->as.block.count == 1);
    REQUIRE(inner_block->as.block.statements[0]->type == STMT_DEFER);
}

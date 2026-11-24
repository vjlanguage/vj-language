/**
 * @file testException_parsing.cpp
 * @brief Coverage tests for try/catch/finally/throw parsing — all syntax
 *        variants including typed catch, multiple catch clauses, nested try,
 *        finally-only, throw expressions, etc.
 */

#include "doctest/doctest.h"

#include <cstdio>
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#include <cstdlib>
#include <cstring>

#include "vj/arena.hpp"
extern "C" {
#include "parser/llstar_test_helpers.h"
}

static ASTProgram* parse_source(const char* source, Arena* arena, bool* had_error) {
    return test_parse_program_llstar(source, arena, had_error);
}

// Helper to get first statement in first function body
static ASTStmt* get_first_body_stmt(ASTProgram* prog) {
    ASTDecl const* decl = prog->declarations[0];
    ASTStmt const* body = decl->as.func.body;
    return body->as.block.statements[0];
}

// ============================================================================
// Basic try/catch
// ============================================================================

TEST_CASE("try_catch_basic") {
    const char* source =
        "func test() {\n"
        "    try {\n"
        "        risky();\n"
        "    } catch (e) {\n"
        "        handle(e);\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    REQUIRE(stmt->type == STMT_TRY);

    ASTTryCatchStmt const* tc = &stmt->as.try_catch;
    REQUIRE(tc->try_body != nullptr);
    REQUIRE(tc->catch_count == 1);
    REQUIRE(tc->catch_clauses != nullptr);
    REQUIRE(tc->finally_body == nullptr);

    // Check catch clause
    ASTCatchClause const* clause = &tc->catch_clauses[0];
    REQUIRE(clause->var_name != nullptr);
    REQUIRE(std::strncmp("e", clause->var_name, clause->var_name_length) == 0);
    REQUIRE(clause->body != nullptr);

    arena_destroy(arena);
}

// ============================================================================
// Try/catch with typed catch
// ============================================================================

TEST_CASE("try_catch_typed") {
    const char* source =
        "func test() {\n"
        "    try {\n"
        "        divide(a, b);\n"
        "    } catch (e: DivisionError) {\n"
        "        print(\"division error\");\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    REQUIRE(stmt->type == STMT_TRY);

    ASTTryCatchStmt const* tc = &stmt->as.try_catch;
    REQUIRE(tc->catch_count == 1);

    ASTCatchClause const* clause = &tc->catch_clauses[0];
    REQUIRE(std::strncmp("e", clause->var_name, clause->var_name_length) == 0);
    REQUIRE(clause->type_name != nullptr);
    REQUIRE(std::strncmp("DivisionError", clause->type_name, clause->type_name_length) == 0);

    arena_destroy(arena);
}

// ============================================================================
// Multiple catch clauses
// ============================================================================

TEST_CASE("try_multiple_catches") {
    const char* source =
        "func test() {\n"
        "    try {\n"
        "        process();\n"
        "    } catch (e: IOError) {\n"
        "        handleIO(e);\n"
        "    } catch (e: ParseError) {\n"
        "        handleParse(e);\n"
        "    } catch (e) {\n"
        "        handleGeneric(e);\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    REQUIRE(stmt->type == STMT_TRY);

    ASTTryCatchStmt const* tc = &stmt->as.try_catch;
    REQUIRE(tc->catch_count == 3);

    // First catch: typed IOError
    REQUIRE(std::strncmp("e", tc->catch_clauses[0].var_name, tc->catch_clauses[0].var_name_length) == 0);
    REQUIRE(tc->catch_clauses[0].type_name != nullptr);
    REQUIRE(std::strncmp("IOError", tc->catch_clauses[0].type_name, tc->catch_clauses[0].type_name_length) == 0);

    // Second catch: typed ParseError
    REQUIRE(tc->catch_clauses[1].type_name != nullptr);
    REQUIRE(std::strncmp("ParseError", tc->catch_clauses[1].type_name, tc->catch_clauses[1].type_name_length) == 0);

    // Third catch: untyped
    REQUIRE(std::strncmp("e", tc->catch_clauses[2].var_name, tc->catch_clauses[2].var_name_length) == 0);

    arena_destroy(arena);
}

// ============================================================================
// Try/catch/finally
// ============================================================================

TEST_CASE("try_catch_finally") {
    const char* source =
        "func test() {\n"
        "    try {\n"
        "        open();\n"
        "    } catch (e) {\n"
        "        log(e);\n"
        "    } finally {\n"
        "        close();\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    REQUIRE(stmt->type == STMT_TRY);

    ASTTryCatchStmt const* tc = &stmt->as.try_catch;
    REQUIRE(tc->try_body != nullptr);
    REQUIRE(tc->catch_count == 1);
    REQUIRE(tc->finally_body != nullptr);

    arena_destroy(arena);
}

// ============================================================================
// Try/finally (no catch)
// ============================================================================

TEST_CASE("try_finally_no_catch") {
    const char* source =
        "func test() {\n"
        "    try {\n"
        "        acquire();\n"
        "    } finally {\n"
        "        release();\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    REQUIRE(stmt->type == STMT_TRY);

    ASTTryCatchStmt const* tc = &stmt->as.try_catch;
    REQUIRE(tc->try_body != nullptr);
    REQUIRE(tc->catch_count == 0);
    REQUIRE(tc->finally_body != nullptr);

    arena_destroy(arena);
}

// ============================================================================
// Throw statement
// ============================================================================

TEST_CASE("throw_string_literal") {
    const char* source =
        "func test() {\n"
        "    throw \"something went wrong\";\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    REQUIRE(stmt->type == STMT_THROW);
    REQUIRE(stmt->as.throw_stmt.value != nullptr);
    REQUIRE(stmt->as.throw_stmt.value->type == EXPR_STRING);

    arena_destroy(arena);
}

TEST_CASE("throw_identifier") {
    const char* source =
        "func test() {\n"
        "    throw error;\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    REQUIRE(stmt->type == STMT_THROW);
    REQUIRE(stmt->as.throw_stmt.value != nullptr);
    REQUIRE(stmt->as.throw_stmt.value->type == EXPR_IDENTIFIER);

    arena_destroy(arena);
}

TEST_CASE("throw_expression") {
    const char* source =
        "func test() {\n"
        "    throw createError(404);\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    REQUIRE(stmt->type == STMT_THROW);
    REQUIRE(stmt->as.throw_stmt.value != nullptr);
    REQUIRE(stmt->as.throw_stmt.value->type == EXPR_CALL);

    arena_destroy(arena);
}

// ============================================================================
// Nested try/catch
// ============================================================================

TEST_CASE("nested_try_catch") {
    const char* source =
        "func test() {\n"
        "    try {\n"
        "        try {\n"
        "            inner();\n"
        "        } catch (e) {\n"
        "            handleInner(e);\n"
        "        }\n"
        "    } catch (e) {\n"
        "        handleOuter(e);\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTStmt const* outer = get_first_body_stmt(prog);
    REQUIRE(outer->type == STMT_TRY);

    ASTTryCatchStmt const* outer_tc = &outer->as.try_catch;
    REQUIRE(outer_tc->catch_count == 1);

    // Inner try is inside outer try body
    REQUIRE(outer_tc->try_body != nullptr);
    REQUIRE(outer_tc->try_body->type == STMT_BLOCK);
    REQUIRE(outer_tc->try_body->as.block.count == 1);

    ASTStmt const* inner = outer_tc->try_body->as.block.statements[0];
    REQUIRE(inner->type == STMT_TRY);
    REQUIRE(inner->as.try_catch.catch_count == 1);

    arena_destroy(arena);
}

// ============================================================================
// Try/catch in various contexts
// ============================================================================

TEST_CASE("try_catch_in_loop") {
    const char* source =
        "func test() {\n"
        "    for (let i = 0; i < 10; i = i + 1) {\n"
        "        try {\n"
        "            process(i);\n"
        "        } catch (e) {\n"
        "            log(e);\n"
        "        }\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTStmt const* for_stmt = get_first_body_stmt(prog);
    REQUIRE(for_stmt->type == STMT_FOR);

    ASTStmt const* try_stmt = for_stmt->as.for_stmt.body->as.block.statements[0];
    REQUIRE(try_stmt->type == STMT_TRY);

    arena_destroy(arena);
}

TEST_CASE("try_catch_with_return") {
    const char* source =
        "func test() -> int {\n"
        "    try {\n"
        "        return compute();\n"
        "    } catch (e) {\n"
        "        return 0;\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    REQUIRE(stmt->type == STMT_TRY);

    ASTTryCatchStmt const* tc = &stmt->as.try_catch;
    // Try body should contain a return
    REQUIRE(tc->try_body->as.block.count == 1);
    REQUIRE(tc->try_body->as.block.statements[0]->type == STMT_RETURN);

    // Catch body should contain a return
    REQUIRE(tc->catch_clauses[0].body->as.block.count == 1);
    REQUIRE(tc->catch_clauses[0].body->as.block.statements[0]->type == STMT_RETURN);

    arena_destroy(arena);
}

TEST_CASE("try_catch_with_throw_inside") {
    const char* source =
        "func test() {\n"
        "    try {\n"
        "        throw \"error\";\n"
        "    } catch (e) {\n"
        "        throw e;\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    REQUIRE(stmt->type == STMT_TRY);

    ASTTryCatchStmt const* tc = &stmt->as.try_catch;
    // Try body has throw
    REQUIRE(tc->try_body->as.block.statements[0]->type == STMT_THROW);
    // Catch body re-throws
    REQUIRE(tc->catch_clauses[0].body->as.block.statements[0]->type == STMT_THROW);

    arena_destroy(arena);
}

TEST_CASE("try_catch_with_defer") {
    const char* source =
        "func test() {\n"
        "    defer cleanup();\n"
        "    try {\n"
        "        risky();\n"
        "    } catch (e) {\n"
        "        handle(e);\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram const* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTDecl const* decl = prog->declarations[0];
    ASTStmt const* body = decl->as.func.body;
    REQUIRE(body->as.block.count == 2);
    REQUIRE(body->as.block.statements[0]->type == STMT_DEFER);
    REQUIRE(body->as.block.statements[1]->type == STMT_TRY);

    arena_destroy(arena);
}

// ============================================================================
// Empty blocks
// ============================================================================

TEST_CASE("try_empty_catch_body") {
    const char* source =
        "func test() {\n"
        "    try {\n"
        "        risky();\n"
        "    } catch (e) {\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    REQUIRE(stmt->type == STMT_TRY);

    ASTTryCatchStmt const* tc = &stmt->as.try_catch;
    REQUIRE(tc->catch_count == 1);
    // Catch body should be empty block
    REQUIRE(tc->catch_clauses[0].body->type == STMT_BLOCK);
    REQUIRE(tc->catch_clauses[0].body->as.block.count == 0);

    arena_destroy(arena);
}

TEST_CASE("try_multiple_statements_in_body") {
    const char* source =
        "func test() {\n"
        "    try {\n"
        "        let x = 1;\n"
        "        let y = 2;\n"
        "        compute(x, y);\n"
        "    } catch (e) {\n"
        "        log(e);\n"
        "        recover();\n"
        "    }\n"
        "}";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);
    bool had_error;
    ASTProgram* prog = parse_source(source, arena, &had_error);
    REQUIRE(!had_error);
    REQUIRE(prog != nullptr);

    ASTStmt const* stmt = get_first_body_stmt(prog);
    REQUIRE(stmt->type == STMT_TRY);

    ASTTryCatchStmt const* tc = &stmt->as.try_catch;
    REQUIRE(tc->try_body->as.block.count == 3);
    REQUIRE(tc->catch_clauses[0].body->as.block.count == 2);

    arena_destroy(arena);
}

#include "vj/ast.hpp"

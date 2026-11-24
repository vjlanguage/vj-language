/**
 * @file testTryCatch.cpp
 * @brief Tests for try-catch-finally statement parsing
 *
 * Tests all forms of try-catch-finally statements:
 * - try { ... } catch (e) { ... }
 * - try { ... } catch (e: ErrorType) { ... }
 * - try { ... } finally { ... }
 * - try { ... } catch (e) { ... } finally { ... }
 * - Multiple catch clauses
 */

#include "doctest/doctest.h"

#include "vj/arena.hpp"
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;
extern "C" {
#include "parser/llstar_test_helpers.h"
}

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>

// Helper function to parse a statement
static ASTStmt* parse_stmt(Arena* arena, const char* source) {

    LLStarParser* parser = llstar_parser_create(source, arena);

    return reinterpret_cast<ASTStmt*>(llstar_parse_statement(parser));
}

// ============================================================================
// Basic Try-Catch Tests
// ============================================================================

static void assert_single_catch_shape(ASTTryCatchStmt const* try_catch) {
    REQUIRE(try_catch->try_body != nullptr);
    REQUIRE(try_catch->try_body->type == STMT_BLOCK);
    REQUIRE(try_catch->catch_count == 1);
    REQUIRE(try_catch->catch_clauses != nullptr);
    ASTCatchClause const* catch0 = &try_catch->catch_clauses[0];
    REQUIRE(std::strncmp("e", catch0->var_name, catch0->var_name_length) == 0);
    REQUIRE(catch0->type_name == nullptr);
    REQUIRE(catch0->body != nullptr);
    REQUIRE(catch0->body->type == STMT_BLOCK);
    REQUIRE(try_catch->finally_body == nullptr);
}

TEST_CASE("parse_try_single_catch") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    const char* source = "try { x = 1 } catch (e) { x = 2 }";

    ASTStmt const* stmt = parse_stmt(arena, source);
    REQUIRE(stmt != nullptr);
    REQUIRE(stmt->type == STMT_TRY);

    ASTTryCatchStmt const* try_catch = &stmt->as.try_catch;
    assert_single_catch_shape(try_catch);

    arena_destroy(arena);
}

TEST_CASE("parse_try_catch_with_type") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    const char* source = "try { x = 1 } catch (e: Error) { x = 2 }";

    ASTStmt const* stmt = parse_stmt(arena, source);
    REQUIRE(stmt != nullptr);
    REQUIRE(stmt->type == STMT_TRY);

    ASTTryCatchStmt const* try_catch = &stmt->as.try_catch;
    REQUIRE(try_catch->catch_count == 1);

    ASTCatchClause const* catch0 = &try_catch->catch_clauses[0];
    REQUIRE(std::strncmp("e", catch0->var_name, catch0->var_name_length) == 0);
    REQUIRE(catch0->type_name != nullptr);
    REQUIRE(std::strncmp("Error", catch0->type_name, catch0->type_name_length) == 0);

    arena_destroy(arena);
}

TEST_CASE("parse_try_finally_only") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    const char* source = "try { x = 1 } finally { cleanup() }";

    ASTStmt const* stmt = parse_stmt(arena, source);
    REQUIRE(stmt != nullptr);
    REQUIRE(stmt->type == STMT_TRY);

    ASTTryCatchStmt const* try_catch = &stmt->as.try_catch;
    REQUIRE(try_catch->try_body != nullptr);

    // No catch clauses
    REQUIRE(try_catch->catch_count == 0);

    // Has finally block
    REQUIRE(try_catch->finally_body != nullptr);
    REQUIRE(try_catch->finally_body->type == STMT_BLOCK);

    arena_destroy(arena);
}

TEST_CASE("parse_try_catch_finally") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    const char* source = "try { x = 1 } catch (e) { x = 2 } finally { cleanup() }";

    ASTStmt const* stmt = parse_stmt(arena, source);
    REQUIRE(stmt != nullptr);
    REQUIRE(stmt->type == STMT_TRY);

    ASTTryCatchStmt const* try_catch = &stmt->as.try_catch;
    REQUIRE(try_catch->try_body != nullptr);

    // Has catch clause
    REQUIRE(try_catch->catch_count == 1);
    REQUIRE(try_catch->catch_clauses != nullptr);

    // Has finally block
    REQUIRE(try_catch->finally_body != nullptr);

    arena_destroy(arena);
}

// ============================================================================
// Multiple Catch Clauses Tests
// ============================================================================

TEST_CASE("parse_try_multiple_catches") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    const char* source = "try { x = 1 } catch (e: TypeError) { x = 2 } catch (e: ValueError) { x = 3 }";

    ASTStmt const* stmt = parse_stmt(arena, source);
    REQUIRE(stmt != nullptr);
    REQUIRE(stmt->type == STMT_TRY);

    ASTTryCatchStmt const* try_catch = &stmt->as.try_catch;

    // Two catch clauses
    REQUIRE(try_catch->catch_count == 2);
    REQUIRE(try_catch->catch_clauses != nullptr);

    // First catch: TypeError
    ASTCatchClause const* catch0 = &try_catch->catch_clauses[0];
    REQUIRE(std::strncmp("e", catch0->var_name, catch0->var_name_length) == 0);
    REQUIRE(std::strncmp("TypeError", catch0->type_name, catch0->type_name_length) == 0);

    // Second catch: ValueError
    ASTCatchClause const* catch1 = &try_catch->catch_clauses[1];
    REQUIRE(std::strncmp("e", catch1->var_name, catch1->var_name_length) == 0);
    REQUIRE(std::strncmp("ValueError", catch1->type_name, catch1->type_name_length) == 0);

    arena_destroy(arena);
}

TEST_CASE("parse_try_multiple_catches_with_finally") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    const char* source = "try { x = 1 } catch (e: Error) { x = 2 } catch (ex) { x = 3 } finally { done() }";

    ASTStmt const* stmt = parse_stmt(arena, source);
    REQUIRE(stmt != nullptr);
    REQUIRE(stmt->type == STMT_TRY);

    ASTTryCatchStmt const* try_catch = &stmt->as.try_catch;

    // Two catch clauses
    REQUIRE(try_catch->catch_count == 2);

    // First catch with type
    REQUIRE(try_catch->catch_clauses[0].type_name != nullptr);

    // Second catch without type
    REQUIRE(try_catch->catch_clauses[1].type_name == nullptr);
    REQUIRE(std::strncmp("ex", try_catch->catch_clauses[1].var_name, try_catch->catch_clauses[1].var_name_length) == 0);

    // Has finally
    REQUIRE(try_catch->finally_body != nullptr);

    arena_destroy(arena);
}

// ============================================================================
// Edge Cases
// ============================================================================

TEST_CASE("parse_try_nested") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    const char* source = "try { try { x = 1 } catch (inner) { y = 2 } } catch (outer) { z = 3 }";

    ASTStmt const* stmt = parse_stmt(arena, source);
    REQUIRE(stmt != nullptr);
    REQUIRE(stmt->type == STMT_TRY);

    ASTTryCatchStmt const* try_catch = &stmt->as.try_catch;
    REQUIRE(try_catch->try_body != nullptr);
    REQUIRE(try_catch->catch_count == 1);

    // Outer catch variable
    REQUIRE(std::strncmp("outer", try_catch->catch_clauses[0].var_name, try_catch->catch_clauses[0].var_name_length) == 0);

    // Check inner try is in the try body block
    REQUIRE(try_catch->try_body->type == STMT_BLOCK);
    REQUIRE(try_catch->try_body->as.block.count > 0);

    ASTStmt const* inner_stmt = try_catch->try_body->as.block.statements[0];
    REQUIRE(inner_stmt != nullptr);
    REQUIRE(inner_stmt->type == STMT_TRY);

    arena_destroy(arena);
}

TEST_CASE("parse_try_empty_bodies") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    const char* source = "try { } catch (e) { }";

    ASTStmt const* stmt = parse_stmt(arena, source);
    REQUIRE(stmt != nullptr);
    REQUIRE(stmt->type == STMT_TRY);

    ASTTryCatchStmt const* try_catch = &stmt->as.try_catch;

    // Empty try body
    REQUIRE(try_catch->try_body->type == STMT_BLOCK);
    REQUIRE(try_catch->try_body->as.block.count == 0);

    // Empty catch body
    REQUIRE(try_catch->catch_clauses[0].body->type == STMT_BLOCK);
    REQUIRE(try_catch->catch_clauses[0].body->as.block.count == 0);

    arena_destroy(arena);
}

TEST_CASE("parse_try_with_statements_in_body") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    const char* source = "try { x = 1; y = 2; z = 3 } catch (e) { handle(e) }";

    ASTStmt const* stmt = parse_stmt(arena, source);
    REQUIRE(stmt != nullptr);
    REQUIRE(stmt->type == STMT_TRY);

    ASTTryCatchStmt const* try_catch = &stmt->as.try_catch;

    // Try body has multiple statements
    REQUIRE(try_catch->try_body->type == STMT_BLOCK);
    REQUIRE(try_catch->try_body->as.block.count == 3);

    arena_destroy(arena);
}

TEST_CASE("parse_try_three_catches") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    const char* source = "try { x = 1 } catch (a: TypeA) { } catch (b: TypeB) { } catch (c: TypeC) { }";

    ASTStmt const* stmt = parse_stmt(arena, source);
    REQUIRE(stmt != nullptr);
    REQUIRE(stmt->type == STMT_TRY);

    ASTTryCatchStmt const* try_catch = &stmt->as.try_catch;
    REQUIRE(try_catch->catch_count == 3);

    REQUIRE(std::strncmp("a", try_catch->catch_clauses[0].var_name, try_catch->catch_clauses[0].var_name_length) == 0);
    REQUIRE(std::strncmp("TypeA", try_catch->catch_clauses[0].type_name, try_catch->catch_clauses[0].type_name_length) == 0);

    REQUIRE(std::strncmp("b", try_catch->catch_clauses[1].var_name, try_catch->catch_clauses[1].var_name_length) == 0);
    REQUIRE(std::strncmp("TypeB", try_catch->catch_clauses[1].type_name, try_catch->catch_clauses[1].type_name_length) == 0);

    REQUIRE(std::strncmp("c", try_catch->catch_clauses[2].var_name, try_catch->catch_clauses[2].var_name_length) == 0);
    REQUIRE(std::strncmp("TypeC", try_catch->catch_clauses[2].type_name, try_catch->catch_clauses[2].type_name_length) == 0);

    arena_destroy(arena);
}

// ============================================================================
// Throw Statement Tests
// ============================================================================

TEST_CASE("parse_throw_simple") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    const char* source = "throw Error()";

    ASTStmt const* stmt = parse_stmt(arena, source);
    REQUIRE(stmt != nullptr);
    REQUIRE(stmt->type == STMT_THROW);

    ASTThrowStmt const* throw_stmt = &stmt->as.throw_stmt;
    REQUIRE(throw_stmt->value != nullptr);
    REQUIRE(throw_stmt->value->type == EXPR_CALL);

    arena_destroy(arena);
}

TEST_CASE("parse_throw_string_literal") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    const char* source = "throw \"error message\"";

    ASTStmt const* stmt = parse_stmt(arena, source);
    REQUIRE(stmt != nullptr);
    REQUIRE(stmt->type == STMT_THROW);

    ASTThrowStmt const* throw_stmt = &stmt->as.throw_stmt;
    REQUIRE(throw_stmt->value != nullptr);
    REQUIRE(throw_stmt->value->type == EXPR_STRING);

    arena_destroy(arena);
}

TEST_CASE("parse_throw_variable") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    const char* source = "throw err";

    ASTStmt const* stmt = parse_stmt(arena, source);
    REQUIRE(stmt != nullptr);
    REQUIRE(stmt->type == STMT_THROW);

    ASTThrowStmt const* throw_stmt = &stmt->as.throw_stmt;
    REQUIRE(throw_stmt->value != nullptr);
    REQUIRE(throw_stmt->value->type == EXPR_IDENTIFIER);

    arena_destroy(arena);
}

TEST_CASE("parse_throw_in_try") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    const char* source = "try { throw Error() } catch (e) { x = 1 }";

    ASTStmt const* stmt = parse_stmt(arena, source);
    REQUIRE(stmt != nullptr);
    REQUIRE(stmt->type == STMT_TRY);

    ASTTryCatchStmt const* try_catch = &stmt->as.try_catch;
    REQUIRE(try_catch->try_body != nullptr);
    REQUIRE(try_catch->try_body->type == STMT_BLOCK);

    // Check that try body contains a throw statement
    REQUIRE(try_catch->try_body->as.block.count > 0);
    ASTStmt const* inner = try_catch->try_body->as.block.statements[0];
    REQUIRE(inner->type == STMT_THROW);

    arena_destroy(arena);
}

TEST_CASE("parse_throw_in_catch") {
    Arena* arena = arena_create(static_cast<size_t>(1024) * 64);

    const char* source = "try { x = 1 } catch (e) { throw e }";

    ASTStmt const* stmt = parse_stmt(arena, source);
    REQUIRE(stmt != nullptr);
    REQUIRE(stmt->type == STMT_TRY);

    ASTTryCatchStmt const* try_catch = &stmt->as.try_catch;
    ASTCatchClause const* catch0 = &try_catch->catch_clauses[0];

    // Check catch body contains throw
    REQUIRE(catch0->body->type == STMT_BLOCK);
    REQUIRE(catch0->body->as.block.count > 0);

    ASTStmt const* throw_in_catch = catch0->body->as.block.statements[0];
    REQUIRE(throw_in_catch->type == STMT_THROW);

    arena_destroy(arena);
}

#include "vj/ast.hpp"

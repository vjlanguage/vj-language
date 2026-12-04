// Parser integration test for string interpolation
#include "doctest/doctest.h"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/arena.hpp"

#include "vj/parser/parser_session.hpp"

#include <cstring>
#include <cstdio>

TEST_CASE("invalid_template_escape_reports_its_source_location") {
    struct Case { const char* source; std::size_t line, column, offset; };
    const Case cases[]{
        {"func main() -> int { let x = `abc\\u12xz`; return 0; }", 1, 34, 33},
        {"func main() -> int {\n  let x = `hello\n  bad \\u12xz`;\n  return 0;\n}", 3, 7, 44},
        {"func main() -> int { let x = `a ${1} bad \\u12xz`; return 0; }", 1, 42, 41},
        {"func main() -> int {\n let x = `pre ${1}\n more \\xG1`; return 0;\n}", 3, 7, 46},
    };
    for (const auto& test : cases) {
        Arena* arena = arena_create(1024 * 1024);
        REQUIRE(arena != nullptr);
        auto* parser = vj::parser::ParserSession::create(test.source, arena);
        REQUIRE(parser != nullptr);
        parser->set_suppress_diagnostics(true);
        parser->parse_program();
        REQUIRE(parser->has_errors());
        REQUIRE(parser->diagnostic().message == "Invalid template escape");
        const auto location = parser->error_location();
        CHECK(location.line == test.line);
        CHECK(location.column == test.column);
        CHECK(location.offset == test.offset);
        CHECK(parser->diagnostic().lexeme == "\\");
        vj::parser::ParserSession::destroy(parser);
        arena_destroy(arena);
    }
}

static void assert_basic_interpolation(const ASTVarDecl* var) {
    REQUIRE_MESSAGE(var->initializer != nullptr, "Expected initializer");
    REQUIRE_MESSAGE(var->initializer->type == EXPR_INTERPOLATED, "Expected interpolated string");
    const ASTInterpolatedStr* interp = &var->initializer->as.interpolated;
    REQUIRE_MESSAGE(interp->part_count >= 3, "Expected at least 3 parts");
    REQUIRE_MESSAGE(interp->parts[0].is_literal, "First part should be literal");
    REQUIRE_MESSAGE(!interp->parts[1].is_literal, "Second part should be expression");
    REQUIRE_MESSAGE(interp->parts[1].as.expr != nullptr, "Expression should not be null");
    REQUIRE_MESSAGE(interp->parts[1].as.expr->type == EXPR_IDENTIFIER, "Expected identifier");
    REQUIRE_MESSAGE(interp->parts[2].is_literal, "Third part should be literal");
}

static void assert_composite_interpolation(const ASTVarDecl* var) {
    REQUIRE_MESSAGE(var->initializer->type == EXPR_INTERPOLATED, "Expected interpolated string");
    const ASTInterpolatedStr* interp = &var->initializer->as.interpolated;
    REQUIRE_MESSAGE(interp->part_count == 7,
                    "Expected literal/expression parts for all interpolation segments");
    REQUIRE_MESSAGE(!interp->parts[1].is_literal, "Tuple interpolation should contain an expression");
    REQUIRE_MESSAGE(interp->parts[1].as.expr->type == EXPR_TUPLE, "Expected tuple expression");
    REQUIRE_MESSAGE(interp->parts[1].as.expr->as.array.elements[1]->type == EXPR_OBJECT,
                    "Expected object literal nested in tuple");
    REQUIRE_MESSAGE(!interp->parts[3].is_literal, "Call interpolation should contain an expression");
    REQUIRE_MESSAGE(interp->parts[3].as.expr->type == EXPR_CALL, "Expected call expression");
    REQUIRE_MESSAGE(!interp->parts[5].is_literal,
                    "Escaped string interpolation should contain an expression");
    REQUIRE_MESSAGE(interp->parts[5].as.expr->type == EXPR_STRING,
                    "Expected nested escaped string literal");
    REQUIRE_MESSAGE(!interp->parts[6].is_literal,
                    "Adjacent interpolation should remain an expression part");
}

TEST_CASE("test_parse_basic_interpolation") {
    const char* source = "let msg = \"Hello, ${name}!\";";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    REQUIRE_MESSAGE(arena != nullptr, "Arena creation failed");

    vj::parser::ParserSession* pi = vj::parser::ParserSession::create(source, arena);
    REQUIRE_MESSAGE(pi != nullptr, "Parser interface creation failed");

    ASTProgram const* program = pi->parse_program();
    REQUIRE_MESSAGE(program != nullptr, "Parsing failed");
    REQUIRE_MESSAGE(program->decl_count > 0, "Expected at least one declaration");

    ASTDecl const* decl = program->declarations[0];
    REQUIRE_MESSAGE(decl->type == DECL_VARIABLE, "Expected variable declaration");

    ASTVarDecl const* var = &decl->as.var;
    assert_basic_interpolation(var);

    arena_destroy(arena);
}

static void assert_multiple_interpolations(const ASTVarDecl* var) {
    REQUIRE_MESSAGE(var->initializer->type == EXPR_INTERPOLATED, "Expected interpolated string");
    const ASTInterpolatedStr* interp = &var->initializer->as.interpolated;
    // Should have: "Sum: ", expr, ", Product: ", expr, ""
    REQUIRE_MESSAGE(interp->part_count >= 4, "Expected at least 4 parts");

    // Check first expression (a + b)
    bool found_binary = false;
    for (size_t i = 0; i < interp->part_count; i++) {
        if (!interp->parts[i].is_literal &&
            interp->parts[i].as.expr->type == EXPR_BINARY) {
            found_binary = true;
            break;
        }
    }
    REQUIRE_MESSAGE(found_binary, "Expected binary expression in interpolation");
}

TEST_CASE("test_parse_multiple_interpolations") {
    const char* source = "let msg = \"Sum: ${a + b}, Product: ${a * b}\";";
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    REQUIRE_MESSAGE(arena != nullptr, "Arena creation failed");
    vj::parser::ParserSession* pi = vj::parser::ParserSession::create(source, arena);
    ASTProgram const* program = pi->parse_program();
    REQUIRE_MESSAGE(program != nullptr, "Parsing failed");
    assert_multiple_interpolations(&program->declarations[0]->as.var);
    arena_destroy(arena);
}

TEST_CASE("test_parse_nested_braces") {
    const char* source = "let msg = \"Result: ${array[0]}\";";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    REQUIRE_MESSAGE(arena != nullptr, "Arena creation failed");

    vj::parser::ParserSession* pi = vj::parser::ParserSession::create(source, arena);
    ASTProgram const* program = pi->parse_program();

    REQUIRE_MESSAGE(program != nullptr, "Parsing failed");
    ASTDecl const* decl = program->declarations[0];
    ASTVarDecl const* var = &decl->as.var;

    REQUIRE_MESSAGE(var->initializer->type == EXPR_INTERPOLATED, "Expected interpolated string");

    const ASTInterpolatedStr* interp = &var->initializer->as.interpolated;
    REQUIRE_MESSAGE(interp->part_count >= 2, "Expected at least 2 parts");

    // Find the index expression
    bool found_index = false;
    for (size_t i = 0; i < interp->part_count; i++) {
        if (!interp->parts[i].is_literal &&
            interp->parts[i].as.expr->type == EXPR_INDEX) {
            found_index = true;
            break;
        }
    }
    REQUIRE_MESSAGE(found_index, "Expected index expression in interpolation");

    arena_destroy(arena);
}

TEST_CASE("test_parse_expression_interpolation") {
    const char* source = "let msg = \"Value: ${x * 2 + 1}\";";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    REQUIRE_MESSAGE(arena != nullptr, "Arena creation failed");

    vj::parser::ParserSession* pi = vj::parser::ParserSession::create(source, arena);
    ASTProgram const* program = pi->parse_program();

    REQUIRE_MESSAGE(program != nullptr, "Parsing failed");
    ASTDecl const* decl = program->declarations[0];
    ASTVarDecl const* var = &decl->as.var;

    REQUIRE_MESSAGE(var->initializer->type == EXPR_INTERPOLATED, "Expected interpolated string");

    const ASTInterpolatedStr* interp = &var->initializer->as.interpolated;

    // Find the complex expression
    bool found_expr = false;
    for (size_t i = 0; i < interp->part_count; i++) {
        if (!interp->parts[i].is_literal && interp->parts[i].as.expr != nullptr) {
            found_expr = true;
            break;
        }
    }
    REQUIRE_MESSAGE(found_expr, "Expected expression in interpolation");

    arena_destroy(arena);
}

TEST_CASE("test_parse_composite_and_escaped_interpolation") {
    const char* source = R"(func consume(value: any) -> any { return value; }
let msg = "tuple=${(1, { value: consume(2) })}; call=${consume({ value: 3 })}; escaped=${'a\"b'}${name}"; )";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    REQUIRE_MESSAGE(arena != nullptr, "Arena creation failed");

    vj::parser::ParserSession* pi = vj::parser::ParserSession::create(source, arena);
    ASTProgram const* program = pi->parse_program();
    REQUIRE_MESSAGE(program != nullptr, "Parsing failed");
    REQUIRE_MESSAGE(!pi->has_errors(), "Composite interpolation should parse without errors");

    ASTVarDecl const* var = &program->declarations[1]->as.var;
    assert_composite_interpolation(var);

    arena_destroy(arena);
}

#include "vj/ast.hpp"

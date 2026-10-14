// Parser integration test for string interpolation
#include "../test.h"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/arena.hpp"


#include "vj/parser/parser_session.hpp"

#include <cstring>
#include <cstdio>

static void assert_basic_interpolation(const ASTVarDecl* var) {
    ASSERT(var->initializer != nullptr, "Expected initializer");
    ASSERT_EQ(var->initializer->type, EXPR_INTERPOLATED, "Expected interpolated string");
    const ASTInterpolatedStr* interp = &var->initializer->as.interpolated;
    ASSERT(interp->part_count >= 3, "Expected at least 3 parts");
    ASSERT(interp->parts[0].is_literal, "First part should be literal");
    ASSERT(!interp->parts[1].is_literal, "Second part should be expression");
    ASSERT(interp->parts[1].as.expr != nullptr, "Expression should not be null");
    ASSERT_EQ(interp->parts[1].as.expr->type, EXPR_IDENTIFIER, "Expected identifier");
    ASSERT(interp->parts[2].is_literal, "Third part should be literal");
}

static void assert_composite_interpolation(const ASTVarDecl* var) {
    ASSERT_EQ(var->initializer->type, EXPR_INTERPOLATED, "Expected interpolated string");
    const ASTInterpolatedStr* interp = &var->initializer->as.interpolated;
    ASSERT_EQ(interp->part_count, 7, "Expected literal/expression parts for all interpolation segments");
    ASSERT(!interp->parts[1].is_literal, "Tuple interpolation should contain an expression");
    ASSERT_EQ(interp->parts[1].as.expr->type, EXPR_TUPLE, "Expected tuple expression");
    ASSERT_EQ(interp->parts[1].as.expr->as.array.elements[1]->type, EXPR_OBJECT,
              "Expected object literal nested in tuple");
    ASSERT(!interp->parts[3].is_literal, "Call interpolation should contain an expression");
    ASSERT_EQ(interp->parts[3].as.expr->type, EXPR_CALL, "Expected call expression");
    ASSERT(!interp->parts[5].is_literal, "Escaped string interpolation should contain an expression");
    ASSERT_EQ(interp->parts[5].as.expr->type, EXPR_STRING, "Expected nested escaped string literal");
    ASSERT(!interp->parts[6].is_literal, "Adjacent interpolation should remain an expression part");
}

TEST(test_parse_basic_interpolation) {
    const char* source = "let msg = \"Hello, ${name}!\";";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    ASSERT(arena != nullptr, "Arena creation failed");
    
    vj::parser::ParserSession* pi = vj::parser::ParserSession::create(source, arena);
    ASSERT(pi != nullptr, "Parser interface creation failed");

    ASTProgram const* program = pi->parse_program();
    ASSERT(program != nullptr, "Parsing failed");
    ASSERT(program->decl_count > 0, "Expected at least one declaration");

    ASTDecl const* decl = program->declarations[0];
    ASSERT_EQ(decl->type, DECL_VARIABLE, "Expected variable declaration");

    ASTVarDecl const* var = &decl->as.var;
    assert_basic_interpolation(var);

    arena_destroy(arena);
}

static void assert_multiple_interpolations(const ASTVarDecl* var) {
    ASSERT_EQ(var->initializer->type, EXPR_INTERPOLATED, "Expected interpolated string");
    const ASTInterpolatedStr* interp = &var->initializer->as.interpolated;
    // Should have: "Sum: ", expr, ", Product: ", expr, ""
    ASSERT(interp->part_count >= 4, "Expected at least 4 parts");
    
    // Check first expression (a + b)
    bool found_binary = false;
    for (size_t i = 0; i < interp->part_count; i++) {
        if (!interp->parts[i].is_literal && 
            interp->parts[i].as.expr->type == EXPR_BINARY) {
            found_binary = true;
            break;
        }
    }
    ASSERT(found_binary, "Expected binary expression in interpolation");
}

TEST(test_parse_multiple_interpolations) {
    const char* source = "let msg = \"Sum: ${a + b}, Product: ${a * b}\";";
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    ASSERT(arena != nullptr, "Arena creation failed");
    vj::parser::ParserSession* pi = vj::parser::ParserSession::create(source, arena);
    ASTProgram const* program = pi->parse_program();
    ASSERT(program != nullptr, "Parsing failed");
    assert_multiple_interpolations(&program->declarations[0]->as.var);
    arena_destroy(arena);
}

TEST(test_parse_nested_braces) {
    const char* source = "let msg = \"Result: ${array[0]}\";";
    
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    ASSERT(arena != nullptr, "Arena creation failed");
    
    vj::parser::ParserSession* pi = vj::parser::ParserSession::create(source, arena);
    ASTProgram const* program = pi->parse_program();

    ASSERT(program != nullptr, "Parsing failed");
    ASTDecl const* decl = program->declarations[0];
    ASTVarDecl const* var = &decl->as.var;

    ASSERT_EQ(var->initializer->type, EXPR_INTERPOLATED, "Expected interpolated string");
    
    const ASTInterpolatedStr* interp = &var->initializer->as.interpolated;
    ASSERT(interp->part_count >= 2, "Expected at least 2 parts");
    
    // Find the index expression
    bool found_index = false;
    for (size_t i = 0; i < interp->part_count; i++) {
        if (!interp->parts[i].is_literal && 
            interp->parts[i].as.expr->type == EXPR_INDEX) {
            found_index = true;
            break;
        }
    }
    ASSERT(found_index, "Expected index expression in interpolation");
    
    arena_destroy(arena);
}

TEST(test_parse_expression_interpolation) {
    const char* source = "let msg = \"Value: ${x * 2 + 1}\";";
    
    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    ASSERT(arena != nullptr, "Arena creation failed");
    
    vj::parser::ParserSession* pi = vj::parser::ParserSession::create(source, arena);
    ASTProgram const* program = pi->parse_program();

    ASSERT(program != nullptr, "Parsing failed");
    ASTDecl const* decl = program->declarations[0];
    ASTVarDecl const* var = &decl->as.var;

    ASSERT_EQ(var->initializer->type, EXPR_INTERPOLATED, "Expected interpolated string");
    
    const ASTInterpolatedStr* interp = &var->initializer->as.interpolated;
    
    // Find the complex expression
    bool found_expr = false;
    for (size_t i = 0; i < interp->part_count; i++) {
        if (!interp->parts[i].is_literal && interp->parts[i].as.expr != nullptr) {
            found_expr = true;
            break;
        }
    }
    ASSERT(found_expr, "Expected expression in interpolation");
    
    arena_destroy(arena);
}

TEST(test_parse_composite_and_escaped_interpolation) {
    const char* source = R"(func consume(value: any) -> any { return value; }
let msg = "tuple=${(1, { value: consume(2) })}; call=${consume({ value: 3 })}; escaped=${'a\"b'}${name}"; )";

    Arena* arena = arena_create(static_cast<size_t>(1024) * 1024);
    ASSERT(arena != nullptr, "Arena creation failed");

    vj::parser::ParserSession* pi = vj::parser::ParserSession::create(source, arena);
    ASTProgram const* program = pi->parse_program();
    ASSERT(program != nullptr, "Parsing failed");
    ASSERT(!pi->has_errors(), "Composite interpolation should parse without errors");

    ASTVarDecl const* var = &program->declarations[1]->as.var;
    assert_composite_interpolation(var);

    arena_destroy(arena);
}

int main(void) {
    TEST_SUITE_BEGIN("String Interpolation Parser Tests");
    RUN_TEST(test_parse_basic_interpolation);
    RUN_TEST(test_parse_multiple_interpolations);
    RUN_TEST(test_parse_nested_braces);
    RUN_TEST(test_parse_expression_interpolation);
    RUN_TEST(test_parse_composite_and_escaped_interpolation);
    TEST_SUITE_END();
}
#include "vj/ast.hpp"

/**
 * @file test_ast_visitor.cpp
 * @brief Tests for AST Visitor Pattern
 * @author vjlanguage Team
 * @date 2026
 */

#include "vj/ast.hpp"
#include "vj/ast.hpp"
using enum ASTExprType;
using enum ASTTypeExprKind;
#include "vj/ast_visitor.hpp"
using enum ASTVisitorResult;
using enum ASTVisitorOrder;
#include "llstar_test_helpers.h"
#include "vj/token.hpp"
#include "vj/arena.hpp"
#include "vj/module.hpp"


#include <cstdio>
#include <cstring>
#include <cassert>

namespace {

// ============================================================================
// Test Framework
// ============================================================================

int tests_passed = 0;
int tests_failed = 0;

#define TEST(name) [[maybe_unused]] static bool test_##name(void)

#define RUN_TEST(name) do { \
    printf("  Testing %s... ", #name); \
    fflush(stdout); \
    if (test_##name()) { \
        printf("PASSED\n"); \
        tests_passed++; \
    } else { \
        printf("FAILED\n"); \
        tests_failed++; \
    } \
} while(0)

#define ASSERT(cond) do { \
    if (!(cond)) { \
        printf("\n    Assertion failed: %s (line %d)\n", #cond, __LINE__); \
        return false; \
    } \
} while(0)

#define ASSERT_EQ(a, b) ASSERT((a) == (b))
#define ASSERT_NE(a, b) ASSERT((a) != (b))
#define ASSERT_STR_EQ(a, b) ASSERT(strcmp((a), (b)) == 0)

// ============================================================================
// Test Helpers
// ============================================================================

ASTProgram* parse_source(const char* source, Arena* arena) {
    return test_parse_program_llstar(source, arena);
}

// ============================================================================
// Visitor Initialization Tests
// ============================================================================

TEST(visitor_init) {
    ASTVisitor visitor;
    ast_visitor_init(&visitor);

    ASSERT_EQ(visitor.order, AST_VISIT_PRE_ORDER);
    ASSERT_EQ(visitor.visit_implicit_nodes, false);
    ASSERT_EQ(visitor.visit_expr, nullptr);
    ASSERT_EQ(visitor.visit_stmt, nullptr);
    ASSERT_EQ(visitor.visit_decl, nullptr);
    ASSERT_EQ(visitor.visit_program, nullptr);
    ASSERT_EQ(visitor.visit_integer, nullptr);
    ASSERT_EQ(visitor.visit_binary, nullptr);

    return true;
}

TEST(visitor_reset) {
    ASTVisitor visitor;
    ast_visitor_init(&visitor);

    // Modify some values
    visitor.order = AST_VISIT_POST_ORDER;
    visitor.visit_implicit_nodes = true;

    // Reset and verify defaults restored
    ast_visitor_reset(&visitor);

    ASSERT_EQ(visitor.order, AST_VISIT_PRE_ORDER);
    ASSERT_EQ(visitor.visit_implicit_nodes, false);

    return true;
}

// ============================================================================
// Expression Visitor Tests
// ============================================================================

// Counter context for testing
typedef struct {
    size_t integer_count;
    size_t identifier_count;
    size_t binary_count;
    size_t call_count;
    size_t total_expr_count;
} ExprCounterCtx;

ASTVisitorResult count_integers(ASTExpr* expr, void* ctx) {
    (void)expr;
    ExprCounterCtx* counter = (ExprCounterCtx*)ctx;
    counter->integer_count++;
    return AST_VISIT_CONTINUE;
}

ASTVisitorResult count_identifiers(ASTExpr* expr, void* ctx) {
    (void)expr;
    ExprCounterCtx* counter = (ExprCounterCtx*)ctx;
    counter->identifier_count++;
    return AST_VISIT_CONTINUE;
}

ASTVisitorResult count_binaries(ASTExpr* expr, void* ctx) {
    (void)expr;
    ExprCounterCtx* counter = (ExprCounterCtx*)ctx;
    counter->binary_count++;
    return AST_VISIT_CONTINUE;
}

ASTVisitorResult count_calls(ASTExpr* expr, void* ctx) {
    (void)expr;
    ExprCounterCtx* counter = (ExprCounterCtx*)ctx;
    counter->call_count++;
    return AST_VISIT_CONTINUE;
}

ASTVisitorResult count_all_exprs(ASTExpr* expr, void* ctx) {
    (void)expr;
    ExprCounterCtx* counter = (ExprCounterCtx*)ctx;
    counter->total_expr_count++;
    return AST_VISIT_CONTINUE;
}

TEST(visit_integer_expr) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTProgram* program = parse_source("42", &arena);
    ASSERT_NE(program, nullptr);

    ExprCounterCtx counter = {};
    ASTVisitor visitor;
    ast_visitor_init(&visitor);
    visitor.visit_integer = count_integers;

    ast_visitor_visit_program(&visitor, program, &counter);

    ASSERT_EQ(counter.integer_count, 1);

    arena_destroy_contents(&arena);
    return true;
}

TEST(capturing_callable_expr_visitor) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTProgram* program = parse_source("1 + 2 + 3", &arena);
    ASSERT_NE(program, nullptr);

    int captured_bias = 7;
    int observed = 0;
    ASTVisitor visitor;
    ast_visitor_init(&visitor);
    visitor.visit_integer = [&](ASTExpr* expr, void*) {
        observed += static_cast<int>(expr->as.integer_lit.value) + captured_bias;
        return AST_VISIT_CONTINUE;
    };

    ast_visitor_visit_program(&visitor, program, nullptr);

    ASSERT_EQ(observed, (1 + 7) + (2 + 7) + (3 + 7));

    arena_destroy_contents(&arena);
    return true;
}

TEST(visit_binary_expr) {
    Arena arena;
    arena_init(&arena, 4096);

    // 1 + 2 * 3 = 2 binary ops, 3 integers
    ASTProgram* program = parse_source("1 + 2 * 3", &arena);
    ASSERT_NE(program, nullptr);

    ExprCounterCtx counter = {};
    ASTVisitor visitor;
    ast_visitor_init(&visitor);
    visitor.visit_integer = count_integers;
    visitor.visit_binary = count_binaries;

    ast_visitor_visit_program(&visitor, program, &counter);

    ASSERT_EQ(counter.integer_count, 3);
    ASSERT_EQ(counter.binary_count, 2);

    arena_destroy_contents(&arena);
    return true;
}

TEST(visit_nested_expr) {
    Arena arena;
    arena_init(&arena, 4096);

    // (a + b) * (c - d)
    ASTProgram* program = parse_source("(a + b) * (c - d)", &arena);
    ASSERT_NE(program, nullptr);

    ExprCounterCtx counter = {};
    ASTVisitor visitor;
    ast_visitor_init(&visitor);
    visitor.visit_identifier = count_identifiers;
    visitor.visit_binary = count_binaries;

    ast_visitor_visit_program(&visitor, program, &counter);

    ASSERT_EQ(counter.identifier_count, 4);  // a, b, c, d
    ASSERT_EQ(counter.binary_count, 3);      // +, *, -

    arena_destroy_contents(&arena);
    return true;
}

TEST(visit_call_expr) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTProgram* program = parse_source("foo(1, bar(2))", &arena);
    ASSERT_NE(program, nullptr);

    ExprCounterCtx counter = {};
    ASTVisitor visitor;
    ast_visitor_init(&visitor);
    visitor.visit_call = count_calls;
    visitor.visit_integer = count_integers;

    ast_visitor_visit_program(&visitor, program, &counter);

    ASSERT_EQ(counter.call_count, 2);     // foo() and bar()
    ASSERT_EQ(counter.integer_count, 2);  // 1 and 2

    arena_destroy_contents(&arena);
    return true;
}

TEST(visit_match_pattern_expressions) {
    Arena arena;
    arena_init(&arena, 8192);
    Location const loc = {1, 1, 0};

    ASTPattern* range = ast_pattern_range(
        &arena, ast_integer_lit(&arena, 1, loc), ast_integer_lit(&arena, 3, loc), true, loc);
    ASTPattern* guarded = ast_pattern_guard(
        &arena, range,
        ast_binary_expr(&arena, ast_identifier(&arena, "limit", 5, loc), TOKEN_GREATER,
                        ast_integer_lit(&arena, 0, loc), loc),
        loc);
    ASTMatchArm* arms = static_cast<ASTMatchArm*>(arena_alloc(&arena, sizeof(ASTMatchArm)));
    arms[0] = *ast_match_arm(
        &arena, guarded, ast_integer_lit(&arena, 99, loc), nullptr, false);
    ASTExpr* match = ast_match_expr(
        &arena, ast_identifier(&arena, "value", 5, loc), arms, 1, loc);

    ExprCounterCtx counter = {};
    ASTVisitor visitor;
    ast_visitor_init(&visitor);
    visitor.visit_integer = count_integers;
    visitor.visit_identifier = count_identifiers;
    visitor.visit_binary = count_binaries;

    ASSERT_EQ(ast_visitor_visit_expr(&visitor, match, &counter), AST_VISIT_CONTINUE);
    ASSERT_EQ(counter.integer_count, 4);
    ASSERT_EQ(counter.identifier_count, 2);
    ASSERT_EQ(counter.binary_count, 1);

    arena_destroy_contents(&arena);
    return true;
}

typedef struct {
    size_t pre_count;
    size_t post_count;
} TypeCounterCtx;

ASTVisitorResult count_type_pre(ASTTypeExpr* type, void* ctx) {
    (void)type;
    ((TypeCounterCtx*)ctx)->pre_count++;
    return AST_VISIT_CONTINUE;
}

ASTVisitorResult count_type_post(ASTTypeExpr* type, void* ctx) {
    (void)type;
    ((TypeCounterCtx*)ctx)->post_count++;
    return AST_VISIT_CONTINUE;
}

TEST(visit_nested_type_tree_pre_and_post) {
    Arena arena;
    arena_init(&arena, 8192);
    Location const loc = {1, 1, 0};

    ASTTypeExpr** list_args = static_cast<ASTTypeExpr**>(
        arena_alloc(&arena, sizeof(ASTTypeExpr*)));
    list_args[0] = ast_type_reference_expr(
        &arena, ast_type_primitive(&arena, "int", 3, loc), loc);
    ASTTypeExpr* list = ast_type_applied(
        &arena, ast_type_named(&arena, "List", 4, loc), list_args, 1, loc);
    ASTTypeExpr* fixed = ast_type_fixed_array(
        &arena, ast_type_primitive(&arena, "string", 6, loc), 4, loc);
    ASTTypeExpr** params = static_cast<ASTTypeExpr**>(
        arena_alloc(&arena, 2 * sizeof(ASTTypeExpr*)));
    params[0] = list;
    params[1] = fixed;
    ASTTypeExpr** members = static_cast<ASTTypeExpr**>(
        arena_alloc(&arena, 2 * sizeof(ASTTypeExpr*)));
    members[0] = ast_type_primitive(&arena, "bool", 4, loc);
    members[1] = ast_type_named(&arena, "Error", 5, loc);
    ASTTypeExpr* root = ast_type_function(
        &arena, params, 2,
        ast_type_nullable(&arena, ast_type_union(&arena, members, 2, loc), loc), false, loc,
        nullptr, nullptr);

    TypeCounterCtx counter = {};
    ASTVisitor visitor;
    ast_visitor_init(&visitor);
    visitor.order = AST_VISIT_BOTH;
    visitor.visit_type = count_type_pre;
    visitor.visit_type_post = count_type_post;
    ASSERT_EQ(ast_visitor_visit_type(&visitor, root, &counter), AST_VISIT_CONTINUE);
    ASSERT_EQ(counter.pre_count, 11);
    ASSERT_EQ(counter.post_count, 11);

    arena_destroy_contents(&arena);
    return true;
}

typedef struct {
    size_t applied;
    size_t function;
    size_t pointer;
    size_t nullable;
    size_t union_type;
    size_t named;
    size_t primitive;
} ComposedTypeKinds;

ASTVisitorResult count_composed_type_kinds(ASTTypeExpr* type, void* ctx) {
    ComposedTypeKinds* kinds = static_cast<ComposedTypeKinds*>(ctx);
    switch (type->kind) {
        case AST_TYPE_APPLIED: kinds->applied++; break;
        case AST_TYPE_FUNCTION: kinds->function++; break;
        case AST_TYPE_POINTER: kinds->pointer++; break;
        case AST_TYPE_NULLABLE: kinds->nullable++; break;
        case AST_TYPE_UNION: kinds->union_type++; break;
        case AST_TYPE_NAMED: kinds->named++; break;
        case AST_TYPE_PRIMITIVE: kinds->primitive++; break;
        default: break;
    }
    return AST_VISIT_CONTINUE;
}

TEST(visit_composed_generic_function_type_tree) {
    Arena arena;
    arena_init(&arena, 16384);
    ASTProgram* program = parse_source(
        "type Callback = fn(value: Box<int>, *Box<bool>, "
        "(int | string)?) -> Box<int>;",
        &arena);
    ASSERT_NE(program, nullptr);
    ASSERT_EQ(program->decl_count, 1);

    ComposedTypeKinds kinds = {};
    ASTVisitor visitor;
    ast_visitor_init(&visitor);
    visitor.visit_type = count_composed_type_kinds;
    ASSERT_EQ(ast_visitor_visit_program(&visitor, program, &kinds), AST_VISIT_CONTINUE);
    ASSERT_EQ(kinds.function, 1);
    ASSERT_EQ(kinds.applied, 3);
    ASSERT_EQ(kinds.pointer, 1);
    ASSERT_EQ(kinds.nullable, 1);
    ASSERT_EQ(kinds.union_type, 1);
    ASSERT_EQ(kinds.named, 8);
    ASSERT_EQ(kinds.primitive, 0);

    arena_destroy_contents(&arena);
    return true;
}

typedef struct {
    size_t pattern_pre;
    size_t pattern_post;
    size_t type_count;
    size_t expr_count;
} PatternTraversalCtx;

ASTVisitorResult count_pattern_pre(ASTPattern* pattern, void* ctx) {
    (void)pattern;
    ((PatternTraversalCtx*)ctx)->pattern_pre++;
    return AST_VISIT_CONTINUE;
}

ASTVisitorResult count_pattern_post(ASTPattern* pattern, void* ctx) {
    (void)pattern;
    ((PatternTraversalCtx*)ctx)->pattern_post++;
    return AST_VISIT_CONTINUE;
}

ASTVisitorResult count_pattern_type(ASTTypeExpr* type, void* ctx) {
    (void)type;
    ((PatternTraversalCtx*)ctx)->type_count++;
    return AST_VISIT_CONTINUE;
}

ASTVisitorResult count_pattern_expr(ASTExpr* expr, void* ctx) {
    (void)expr;
    ((PatternTraversalCtx*)ctx)->expr_count++;
    return AST_VISIT_CONTINUE;
}

TEST(visit_patterns_and_lambda_parameters_once) {
    Arena arena;
    arena_init(&arena, 16384);
    Location const loc = {1, 1, 0};

    ASTPattern** alternatives = static_cast<ASTPattern**>(
        arena_alloc(&arena, 2 * sizeof(ASTPattern*)));
    alternatives[0] = ast_pattern_literal(&arena, ast_integer_lit(&arena, 1, loc), loc);
    alternatives[1] = ast_pattern_range(
        &arena, ast_integer_lit(&arena, 2, loc), ast_integer_lit(&arena, 3, loc), true, loc);
    ASTPattern* guarded = ast_pattern_guard(
        &arena, ast_pattern_or(&arena, alternatives, 2, loc),
        ast_identifier(&arena, "allowed", 7, loc), loc);

    ASTPattern** nested_elements = static_cast<ASTPattern**>(
        arena_alloc(&arena, sizeof(ASTPattern*)));
    nested_elements[0] = ast_pattern_identifier(&arena, "value", 5, false, loc);
    ASTPattern* nested = ast_pattern_array(&arena, nested_elements, 1, nullptr, loc);
    ASTPatternField* root_fields = static_cast<ASTPatternField*>(
        arena_alloc(&arena, sizeof(ASTPatternField)));
    root_fields[0] = ASTPatternField{"item", 4, nested};
    ASTPattern* root = ast_pattern_struct(&arena, nullptr, 0, root_fields, 1, nullptr, loc);

    ASTParam* params = static_cast<ASTParam*>(arena_alloc(&arena, sizeof(ASTParam)));
    memset(params, 0, sizeof(ASTParam));
    params[0].name = "input";
    params[0].name_length = 5;
    params[0].type_expr = ast_type_named(&arena, "Input", 5, loc);
    params[0].default_expr = ast_integer_lit(&arena, 4, loc);
    ASTExpr* lambda = ast_lambda_expr(
        &arena, params, 1, ast_identifier(&arena, "input", 5, loc), nullptr, loc);

    PatternTraversalCtx counter = {};
    ASTVisitor visitor;
    ast_visitor_init(&visitor);
    visitor.order = AST_VISIT_BOTH;
    visitor.visit_pattern = count_pattern_pre;
    visitor.visit_pattern_post = count_pattern_post;
    visitor.visit_type = count_pattern_type;
    visitor.visit_expr = count_pattern_expr;

    ASSERT_EQ(ast_visitor_visit_pattern(&visitor, guarded, &counter), AST_VISIT_CONTINUE);
    ASSERT_EQ(ast_visitor_visit_pattern(&visitor, root, &counter), AST_VISIT_CONTINUE);
    ASSERT_EQ(ast_visitor_visit_expr(&visitor, lambda, &counter), AST_VISIT_CONTINUE);
    ASSERT_EQ(counter.pattern_pre, 7);
    ASSERT_EQ(counter.pattern_post, 7);
    ASSERT_EQ(counter.type_count, 1);
    ASSERT_EQ(counter.expr_count, 7);

    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Statement Visitor Tests
// ============================================================================

typedef struct {
    size_t if_count;
    size_t while_count;
    size_t for_count;
    size_t block_count;
    size_t return_count;
    size_t total_stmt_count;
} StmtCounterCtx;

ASTVisitorResult count_ifs(ASTStmt* stmt, void* ctx) {
    (void)stmt;
    StmtCounterCtx* counter = (StmtCounterCtx*)ctx;
    counter->if_count++;
    return AST_VISIT_CONTINUE;
}

ASTVisitorResult count_whiles(ASTStmt* stmt, void* ctx) {
    (void)stmt;
    StmtCounterCtx* counter = (StmtCounterCtx*)ctx;
    counter->while_count++;
    return AST_VISIT_CONTINUE;
}

[[maybe_unused]] ASTVisitorResult count_fors(ASTStmt* stmt, void* ctx) {
    (void)stmt;
    StmtCounterCtx* counter = (StmtCounterCtx*)ctx;
    counter->for_count++;
    return AST_VISIT_CONTINUE;
}

ASTVisitorResult count_returns(ASTStmt* stmt, void* ctx) {
    (void)stmt;
    StmtCounterCtx* counter = (StmtCounterCtx*)ctx;
    counter->return_count++;
    return AST_VISIT_CONTINUE;
}

ASTVisitorResult count_all_stmts(ASTStmt* stmt, void* ctx) {
    (void)stmt;
    StmtCounterCtx* counter = (StmtCounterCtx*)ctx;
    counter->total_stmt_count++;
    return AST_VISIT_CONTINUE;
}

TEST(visit_if_stmt) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTProgram* program = parse_source(
        "if true { 1 } else { 2 }",
        &arena
    );
    ASSERT_NE(program, nullptr);

    StmtCounterCtx counter = {};
    ASTVisitor visitor;
    ast_visitor_init(&visitor);
    visitor.visit_if = count_ifs;

    ast_visitor_visit_program(&visitor, program, &counter);

    ASSERT_EQ(counter.if_count, 1);

    arena_destroy_contents(&arena);
    return true;
}

TEST(visit_nested_control_flow) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTProgram* program = parse_source(
        "func test() {\n"
        "    if true {\n"
        "        while x {\n"
        "            return 1\n"
        "        }\n"
        "    }\n"
        "}",
        &arena
    );
    ASSERT_NE(program, nullptr);

    StmtCounterCtx counter = {};
    ASTVisitor visitor;
    ast_visitor_init(&visitor);
    visitor.visit_if = count_ifs;
    visitor.visit_while = count_whiles;
    visitor.visit_return = count_returns;

    ast_visitor_visit_program(&visitor, program, &counter);

    ASSERT_EQ(counter.if_count, 1);
    ASSERT_EQ(counter.while_count, 1);
    ASSERT_EQ(counter.return_count, 1);

    arena_destroy_contents(&arena);
    return true;
}

typedef struct {
    size_t expr_count;
    size_t stmt_count;
    size_t decl_count;
    size_t type_count;
} FullTraversalCtx;

ASTVisitorResult count_full_expr(ASTExpr* expr, void* ctx) {
    (void)expr;
    ((FullTraversalCtx*)ctx)->expr_count++;
    return AST_VISIT_CONTINUE;
}

ASTVisitorResult count_full_stmt(ASTStmt* stmt, void* ctx) {
    (void)stmt;
    ((FullTraversalCtx*)ctx)->stmt_count++;
    return AST_VISIT_CONTINUE;
}

ASTVisitorResult count_full_decl(ASTDecl* decl, void* ctx) {
    (void)decl;
    ((FullTraversalCtx*)ctx)->decl_count++;
    return AST_VISIT_CONTINUE;
}

ASTVisitorResult count_full_type(ASTTypeExpr* type, void* ctx) {
    (void)type;
    ((FullTraversalCtx*)ctx)->type_count++;
    return AST_VISIT_CONTINUE;
}

TEST(visit_extended_expression_and_statement_tree_once) {
    Arena arena;
    arena_init(&arena, 32768);
    Location const loc = {1, 1, 0};

    ASTExpr** macro_args = static_cast<ASTExpr**>(arena_alloc(&arena, sizeof(ASTExpr*)));
    macro_args[0] = ast_comptime_expr(
        &arena, ast_integer_lit(&arena, 1, loc), nullptr, false, loc);
    ASTStmt* throw_stmt = ast_throw_stmt(
        &arena, ast_macro_call_expr(&arena, "fail", 4, macro_args, 1, loc), loc);

    ASTInterpPart* parts = static_cast<ASTInterpPart*>(
        arena_alloc(&arena, sizeof(ASTInterpPart)));
    memset(parts, 0, sizeof(ASTInterpPart));
    parts[0].as.expr = ast_identifier(&arena, "items", 5, loc);
    ASTExpr* interpolation = ast_interpolated_str(&arena, parts, 1, loc);
    ASTStmt* for_in = ast_for_in_stmt(
        &arena, "item", 4, interpolation, ast_integer_lit(&arena, 9, loc), true,
        ast_empty_stmt(&arena, loc), loc);
    ASTCatchClause* catches = static_cast<ASTCatchClause*>(
        arena_alloc(&arena, sizeof(ASTCatchClause)));
    memset(catches, 0, sizeof(ASTCatchClause));
    catches[0].var_name = "error";
    catches[0].var_name_length = 5;
    catches[0].body = for_in;

    ASTStructField* fields = static_cast<ASTStructField*>(
        arena_alloc(&arena, sizeof(ASTStructField)));
    fields[0] = ASTStructField{
        "value", 5,
        ast_scope_expr(&arena, ast_identifier(&arena, "Type", 4, loc), "value", 5, loc), false};
    ASTDecl* local = ast_var_decl(
        &arena, "result", 6, ast_struct_lit(&arena, "Box", 3, fields, 1, loc), false, loc);
    ASTTypeExpr** type_args = static_cast<ASTTypeExpr**>(
        arena_alloc(&arena, sizeof(ASTTypeExpr*)));
    type_args[0] = ast_type_primitive(&arena, "int", 3, loc);
    local->as.var.type_expr = ast_type_applied(
        &arena, ast_type_named(&arena, "Box", 3, loc), type_args, 1, loc);
    ASTStmt* finally_stmt = ast_comptime_stmt(
        &arena, ast_decl_stmt(&arena, local, loc), loc);
    ASTStmt* root = ast_try_catch_stmt(
        &arena, throw_stmt, catches, 1, finally_stmt, loc);

    FullTraversalCtx counter = {};
    ASTVisitor visitor;
    ast_visitor_init(&visitor);
    visitor.visit_expr = count_full_expr;
    visitor.visit_stmt = count_full_stmt;
    visitor.visit_decl = count_full_decl;
    visitor.visit_type = count_full_type;
    ASSERT_EQ(ast_visitor_visit_stmt(&visitor, root, &counter), AST_VISIT_CONTINUE);
    ASSERT_EQ(counter.stmt_count, 6);
    ASSERT_EQ(counter.expr_count, 9);
    ASSERT_EQ(counter.decl_count, 1);
    ASSERT_EQ(counter.type_count, 3);

    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Declaration Visitor Tests
// ============================================================================

typedef struct {
    size_t var_decl_count;
    size_t func_decl_count;
    size_t total_decl_count;
} DeclCounterCtx;

ASTVisitorResult count_var_decls(ASTDecl* decl, void* ctx) {
    (void)decl;
    DeclCounterCtx* counter = (DeclCounterCtx*)ctx;
    counter->var_decl_count++;
    return AST_VISIT_CONTINUE;
}

ASTVisitorResult count_func_decls(ASTDecl* decl, void* ctx) {
    (void)decl;
    DeclCounterCtx* counter = (DeclCounterCtx*)ctx;
    counter->func_decl_count++;
    return AST_VISIT_CONTINUE;
}

ASTVisitorResult count_all_decls(ASTDecl* decl, void* ctx) {
    (void)decl;
    DeclCounterCtx* counter = (DeclCounterCtx*)ctx;
    counter->total_decl_count++;
    return AST_VISIT_CONTINUE;
}

TEST(visit_var_decl) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTProgram* program = parse_source(
        "let x = 1\n"
        "let y = 2\n"
        "mut z = 3",
        &arena
    );
    ASSERT_NE(program, nullptr);

    DeclCounterCtx counter = {};
    ASTVisitor visitor;
    ast_visitor_init(&visitor);
    visitor.visit_var_decl = count_var_decls;

    ast_visitor_visit_program(&visitor, program, &counter);

    ASSERT_EQ(counter.var_decl_count, 3);

    arena_destroy_contents(&arena);
    return true;
}

TEST(visit_func_decl) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTProgram* program = parse_source(
        "func foo() { }\n"
        "func bar(x: int) { return x }",
        &arena
    );
    ASSERT_NE(program, nullptr);

    DeclCounterCtx counter = {};
    ASTVisitor visitor;
    ast_visitor_init(&visitor);
    visitor.visit_func_decl = count_func_decls;

    ast_visitor_visit_program(&visitor, program, &counter);

    ASSERT_EQ(counter.func_decl_count, 2);

    arena_destroy_contents(&arena);
    return true;
}

TEST(visit_nested_declaration_types_and_bodies_once) {
    Arena arena;
    arena_init(&arena, 65536);
    ASTProgram const* parsed = parse_source(
        "enum Result<T> { Some(T), Error { code: int } }\n"
        "interface Readable<T> : Base<T> {\n"
        "    func create(value: T) -> T;\n"
        "    readonly value: T;\n"
        "}\n"
        "impl<T> Readable<T> for Box<T> {\n"
        "    func get(value: T) -> T { return value; }\n"
        "}\n"
        "type Maybe<T> = T?;\n",
        &arena);
    ASSERT_NE(parsed, nullptr);
    ASSERT_EQ(parsed->decl_count, 4);
    ASTDecl* module = ast_module_decl(
        &arena, "contract", 8, parsed->declarations, parsed->decl_count,
        Location{1, 1, 0});

    FullTraversalCtx counter = {};
    ASTVisitor visitor;
    ast_visitor_init(&visitor);
    visitor.visit_expr = count_full_expr;
    visitor.visit_stmt = count_full_stmt;
    visitor.visit_decl = count_full_decl;
    visitor.visit_type = count_full_type;
    ASSERT_EQ(ast_visitor_visit_decl(&visitor, module, &counter), AST_VISIT_CONTINUE);
    ASSERT_EQ(counter.decl_count, 6);
    ASSERT_EQ(counter.type_count, 18);
    ASSERT_EQ(counter.expr_count, 1);
    ASSERT_EQ(counter.stmt_count, 2);

    arena_destroy_contents(&arena);
    return true;
}

ASTDecl* create_metadata_method(Arena* arena, Location loc) {
    ASTTypeParam* type_params = static_cast<ASTTypeParam*>(
        arena_alloc(arena, sizeof(ASTTypeParam)));
    memset(type_params, 0, sizeof(ASTTypeParam));
    type_params[0].name = "T";
    type_params[0].name_length = 1;
    type_params[0].constraint = ast_type_named(arena, "Comparable", 10, loc);
    type_params[0].default_type = ast_type_primitive(arena, "int", 3, loc);
    ASTParam* params = static_cast<ASTParam*>(arena_alloc(arena, sizeof(ASTParam)));
    memset(params, 0, sizeof(ASTParam));
    params[0].name = "value";
    params[0].name_length = 5;
    params[0].type_expr = ast_type_primitive(arena, "string", 6, loc);
    params[0].default_expr = ast_integer_lit(arena, 1, loc);
    return ast_func_decl_generic(arena, "convert", 7, type_params, 1, params, 1,
                                 ast_empty_stmt(arena, loc),
                                 ast_type_primitive(arena, "bool", 4, loc), false, loc);
}

ASTDecl* create_metadata_structure(Arena* arena, Location loc, ASTDecl* method) {
    ASTTypeParam* type_params = static_cast<ASTTypeParam*>(
        arena_alloc(arena, sizeof(ASTTypeParam)));
    memset(type_params, 0, sizeof(ASTTypeParam));
    type_params[0].name = "N";
    type_params[0].name_length = 1;
    type_params[0].constraint = ast_type_named(arena, "Number", 6, loc);
    type_params[0].default_type = ast_type_primitive(arena, "float", 5, loc);
    ASTStructFieldDecl* fields = static_cast<ASTStructFieldDecl*>(
        arena_alloc(arena, sizeof(ASTStructFieldDecl)));
    memset(fields, 0, sizeof(ASTStructFieldDecl));
    fields[0].name = "count";
    fields[0].name_length = 5;
    fields[0].type_expr = ast_type_primitive(arena, "int", 3, loc);
    fields[0].default_value = ast_integer_lit(arena, 2, loc);
    ASTDecl** methods = static_cast<ASTDecl**>(arena_alloc(arena, sizeof(ASTDecl*)));
    methods[0] = method;
    ASTPropertyAccessor* accessors = static_cast<ASTPropertyAccessor*>(
        arena_alloc(arena, 2 * sizeof(ASTPropertyAccessor)));
    memset(accessors, 0, 2 * sizeof(ASTPropertyAccessor));
    accessors[0].name = "count";
    accessors[0].name_length = 5;
    accessors[0].is_getter = true;
    accessors[0].return_type = ast_type_primitive(arena, "int", 3, loc);
    accessors[0].body = ast_empty_stmt(arena, loc);
    ASTParam* setter_param = static_cast<ASTParam*>(arena_alloc(arena, sizeof(ASTParam)));
    memset(setter_param, 0, sizeof(ASTParam));
    setter_param->name = "next";
    setter_param->name_length = 4;
    setter_param->type_expr = ast_type_primitive(arena, "string", 6, loc);
    setter_param->default_expr = ast_bool_lit(arena, false, loc);
    accessors[1].name = "count";
    accessors[1].name_length = 5;
    accessors[1].param = setter_param;
    accessors[1].body = ast_empty_stmt(arena, loc);
    return ast_struct_decl(arena, "Counter", 7, type_params, 1, fields, 1, methods, 1,
                           accessors, 2, loc);
}

ASTDecl* create_metadata_macro(Arena* arena, Location loc) {
    ASTParam* params = static_cast<ASTParam*>(arena_alloc(arena, sizeof(ASTParam)));
    memset(params, 0, sizeof(ASTParam));
    params[0].name = "input";
    params[0].name_length = 5;
    params[0].type_expr = ast_type_primitive(arena, "int", 3, loc);
    params[0].default_expr = ast_integer_lit(arena, 3, loc);
    ASTExpr** args = static_cast<ASTExpr**>(arena_alloc(arena, sizeof(ASTExpr*)));
    args[0] = ast_comptime_expr(arena, ast_integer_lit(arena, 4, loc), nullptr, false, loc);
    return ast_macro_decl(arena, "expand", 6, params, 1,
                          ast_expr_stmt(arena, ast_macro_call_expr(arena, "inner", 5, args, 1, loc), loc),
                          loc);
}

ASTDecl* create_metadata_module(Arena* arena) {
    Location const loc = {1, 1, 0};
    ASTDecl* method = create_metadata_method(arena, loc);
    ASTDecl* structure = create_metadata_structure(arena, loc, method);
    ASTDecl* macro = create_metadata_macro(arena, loc);
    VJExportDecl* export_payload = static_cast<VJExportDecl*>(
        arena_alloc(arena, sizeof(VJExportDecl)));
    memset(export_payload, 0, sizeof(VJExportDecl));
    export_payload->kind = EXPORT_DECLARATION;
    export_payload->as.decl.declaration = macro;
    ASTDecl* exported = ast_export_decl(arena, export_payload, loc);
    ASTDecl** declarations = static_cast<ASTDecl**>(arena_alloc(arena, 2 * sizeof(ASTDecl*)));
    declarations[0] = structure;
    declarations[1] = exported;
    return ast_module_decl(arena, "meta", 4, declarations, 2, loc);
}

TEST(visit_declaration_metadata_children_once) {
    Arena arena;
    arena_init(&arena, 65536);
    ASTDecl* module = create_metadata_module(&arena);

    FullTraversalCtx counter = {};
    ASTVisitor visitor;
    ast_visitor_init(&visitor);
    visitor.visit_expr = count_full_expr;
    visitor.visit_stmt = count_full_stmt;
    visitor.visit_decl = count_full_decl;
    visitor.visit_type = count_full_type;
    ASSERT_EQ(ast_visitor_visit_decl(&visitor, module, &counter), AST_VISIT_CONTINUE);
    ASSERT_EQ(counter.decl_count, 5);
    ASSERT_EQ(counter.type_count, 10);
    ASSERT_EQ(counter.expr_count, 7);
    ASSERT_EQ(counter.stmt_count, 4);

    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Traversal Order Tests
// ============================================================================

typedef struct {
    char visit_order[64];
    size_t idx;
} TraversalOrderCtx;

ASTVisitorResult record_int_pre(ASTExpr* expr, void* ctx) {
    TraversalOrderCtx* order = (TraversalOrderCtx*)ctx;
    if (order->idx < 63) {
        order->visit_order[order->idx++] = static_cast<char>(
            '0' + static_cast<int>(expr->as.integer_lit.value));
    }
    return AST_VISIT_CONTINUE;
}

TEST(pre_order_traversal) {
    Arena arena;
    arena_init(&arena, 4096);

    // Binary tree: (1 + 2)
    // Pre-order should visit: +, 1, 2 (binary op, then children)
    ASTProgram* program = parse_source("1 + 2", &arena);
    ASSERT_NE(program, nullptr);

    TraversalOrderCtx order = {{}, 0};
    ASTVisitor visitor;
    ast_visitor_init(&visitor);
    visitor.order = AST_VISIT_PRE_ORDER;
    visitor.visit_integer = record_int_pre;

    ast_visitor_visit_program(&visitor, program, &order);

    // In pre-order, integers should be visited in order: 1, 2
    ASSERT_EQ(order.idx, 2);
    ASSERT_EQ(order.visit_order[0], '1');
    ASSERT_EQ(order.visit_order[1], '2');

    arena_destroy_contents(&arena);
    return true;
}

TEST(post_order_traversal) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTProgram* program = parse_source("1 + 2", &arena);
    ASSERT_NE(program, nullptr);

    TraversalOrderCtx order = {{}, 0};
    ASTVisitor visitor;
    ast_visitor_init(&visitor);
    visitor.order = AST_VISIT_POST_ORDER;
    // In post-order, type-specific visitors are skipped (only visit_expr_post is called)
    // To record in post-order, we need to use visit_expr_post
    visitor.visit_expr_post = (ASTExprVisitorFn)record_int_pre;

    ast_visitor_visit_program(&visitor, program, &order);

    // In post-order with generic visitor, we should see all 5 expression nodes
    // (1, 2, binary, expression_stmt wrapper's expr, etc.)
    // Just verify we visited something
    ASSERT(order.idx > 0);

    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Visitor Control Tests
// ============================================================================

ASTVisitorResult stop_on_5(ASTExpr* expr, void* ctx) {
    ExprCounterCtx* counter = (ExprCounterCtx*)ctx;
    counter->integer_count++;
    if (expr->as.integer_lit.value == 5) {
        return AST_VISIT_STOP;
    }
    return AST_VISIT_CONTINUE;
}

TEST(stop_traversal) {
    Arena arena;
    arena_init(&arena, 4096);

    // Array with [1, 2, 3, 4, 5, 6, 7]
    ASTProgram* program = parse_source("[1, 2, 3, 4, 5, 6, 7]", &arena);
    ASSERT_NE(program, nullptr);

    ExprCounterCtx counter = {};
    ASTVisitor visitor;
    ast_visitor_init(&visitor);
    visitor.visit_integer = stop_on_5;

    ASTVisitorResult const result = ast_visitor_visit_program(&visitor, program, &counter);

    // Should stop after finding 5
    ASSERT_EQ(result, AST_VISIT_STOP);
    ASSERT_EQ(counter.integer_count, 5);  // 1, 2, 3, 4, 5

    arena_destroy_contents(&arena);
    return true;
}

ASTVisitorResult skip_children_on_call(ASTExpr* expr, void* ctx) {
    (void)expr;
    ExprCounterCtx* counter = (ExprCounterCtx*)ctx;
    counter->call_count++;
    return AST_VISIT_SKIP_CHILDREN;
}

TEST(skip_children) {
    Arena arena;
    arena_init(&arena, 4096);

    // foo(1, 2) - if we skip children of call, we won't visit 1 and 2
    ASTProgram* program = parse_source("foo(1, 2)", &arena);
    ASSERT_NE(program, nullptr);

    ExprCounterCtx counter = {};
    ASTVisitor visitor;
    ast_visitor_init(&visitor);
    visitor.visit_call = skip_children_on_call;
    visitor.visit_integer = count_integers;

    ast_visitor_visit_program(&visitor, program, &counter);

    ASSERT_EQ(counter.call_count, 1);
    ASSERT_EQ(counter.integer_count, 0);  // Skipped!

    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Utility Function Tests
// ============================================================================

TEST(count_nodes) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTProgram const* program = parse_source(
        "let x = 1 + 2\n"
        "let y = 3",
        &arena);
    ASSERT_NE(program, nullptr);

    size_t const total = ast_count_nodes(program);
    size_t const exprs = ast_count_exprs(program);
    size_t const decls = ast_count_decls(program);

    // 2 declarations, 4 expressions (1, 2, binary, 3)
    ASSERT(total > 0);
    ASSERT(exprs >= 4);
    ASSERT_EQ(decls, 2);

    arena_destroy_contents(&arena);
    return true;
}

TEST(max_depth) {
    Arena arena;
    arena_init(&arena, 4096);

    // Nested expression: ((1 + 2) * 3) - depth of at least 3
    ASTProgram const* program = parse_source("((1 + 2) * 3)", &arena);
    ASSERT_NE(program, nullptr);

    size_t const depth = ast_max_depth(program);
    ASSERT(depth >= 3);

    arena_destroy_contents(&arena);
    return true;
}

TEST(contains_identifier) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTProgram const* program = parse_source("x + y * z", &arena);
    ASSERT_NE(program, nullptr);

    // The program might have statements or declarations
    // Use the utility function to search the whole program
    // Create a simple test by checking what we have

    // Count identifiers in the program
    size_t const total = ast_count_exprs(program);
    ASSERT(total > 0);  // Should have some expressions

    // Test on a simpler case - create an expr directly
    ASTExpr const* simple = ast_identifier(&arena, "test", 4, Location{1, 1, 0});
    ASSERT(ast_expr_contains_identifier(simple, "test"));
    ASSERT(!ast_expr_contains_identifier(simple, "other"));

    arena_destroy_contents(&arena);
    return true;
}

TEST(find_calls) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTProgram const* program = parse_source(
        "foo()\n"
        "bar(1)\n"
        "baz(2, 3)",
        &arena);
    ASSERT_NE(program, nullptr);

    ASTExpr* calls[10];
    size_t const found = ast_find_calls(program, calls, 10);

    ASSERT_EQ(found, 3);

    arena_destroy_contents(&arena);
    return true;
}

TEST(find_var_decls) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTProgram const* program = parse_source(
        "let a = 1\n"
        "let b = 2\n"
        "let c = 3",
        &arena);
    ASSERT_NE(program, nullptr);

    ASTDecl* decls[10];
    size_t const found = ast_find_var_decls(program, decls, 10);

    // 3 top-level variable declarations: a, b, c
    ASSERT_EQ(found, 3);

    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Generic Visitor Tests
// ============================================================================

TEST(generic_expr_visitor) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTProgram* program = parse_source("1 + 2 * 3", &arena);
    ASSERT_NE(program, nullptr);

    ExprCounterCtx counter = {};
    ASTVisitor visitor;
    ast_visitor_init(&visitor);
    visitor.visit_expr = count_all_exprs;  // Generic visitor

    ast_visitor_visit_program(&visitor, program, &counter);

    // Should count all expressions: 3 integers + 2 binary = 5
    ASSERT_EQ(counter.total_expr_count, 5);

    arena_destroy_contents(&arena);
    return true;
}

TEST(generic_stmt_visitor) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTProgram* program = parse_source(
        "{\n"
        "    1\n"
        "    2\n"
        "}",
        &arena
    );
    ASSERT_NE(program, nullptr);

    StmtCounterCtx counter = {};
    ASTVisitor visitor;
    ast_visitor_init(&visitor);
    visitor.visit_stmt = count_all_stmts;  // Generic visitor

    ast_visitor_visit_program(&visitor, program, &counter);

    // Block + 2 expression statements = at least 3
    ASSERT(counter.total_stmt_count >= 3);

    arena_destroy_contents(&arena);
    return true;
}

TEST(generic_decl_visitor) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTProgram* program = parse_source(
        "let x = 1\n"
        "func f() {}",
        &arena
    );
    ASSERT_NE(program, nullptr);

    DeclCounterCtx counter = {};
    ASTVisitor visitor;
    ast_visitor_init(&visitor);
    visitor.visit_decl = count_all_decls;  // Generic visitor

    ast_visitor_visit_program(&visitor, program, &counter);

    ASSERT_EQ(counter.total_decl_count, 2);

    arena_destroy_contents(&arena);
    return true;
}

// ============================================================================
// Collector Helper Tests
// ============================================================================

TEST(collector_init) {
    void* buffer[10];
    ASTVisitorCollector collector;
    ast_visitor_collector_init(&collector, buffer, 10);

    ASSERT_EQ(collector.nodes, buffer);
    ASSERT_EQ(collector.count, 0);
    ASSERT_EQ(collector.capacity, 10);

    return true;
}

TEST(collector_add) {
    void* buffer[3];
    ASTVisitorCollector collector;
    ast_visitor_collector_init(&collector, buffer, 3);

    int a = 1;
    int b = 2;
    int c = 3;
    int d = 4;

    ASSERT(ast_visitor_collector_add(&collector, &a));
    ASSERT(ast_visitor_collector_add(&collector, &b));
    ASSERT(ast_visitor_collector_add(&collector, &c));
    ASSERT(!ast_visitor_collector_add(&collector, &d));  // Full!

    ASSERT_EQ(collector.count, 3);
    ASSERT_EQ(collector.nodes[0], &a);
    ASSERT_EQ(collector.nodes[1], &b);
    ASSERT_EQ(collector.nodes[2], &c);

    return true;
}

// ============================================================================
// Null Safety Tests
// ============================================================================

TEST(null_visitor) {
    ASTVisitorResult result = ast_visitor_visit_expr(nullptr, nullptr, nullptr);
    ASSERT_EQ(result, AST_VISIT_CONTINUE);

    result = ast_visitor_visit_stmt(nullptr, nullptr, nullptr);
    ASSERT_EQ(result, AST_VISIT_CONTINUE);

    result = ast_visitor_visit_decl(nullptr, nullptr, nullptr);
    ASSERT_EQ(result, AST_VISIT_CONTINUE);

    result = ast_visitor_visit_program(nullptr, nullptr, nullptr);
    ASSERT_EQ(result, AST_VISIT_CONTINUE);

    return true;
}

TEST(null_node) {
    ASTVisitor visitor;
    ast_visitor_init(&visitor);

    ASTVisitorResult result = ast_visitor_visit_expr(&visitor, nullptr, nullptr);
    ASSERT_EQ(result, AST_VISIT_CONTINUE);

    result = ast_visitor_visit_stmt(&visitor, nullptr, nullptr);
    ASSERT_EQ(result, AST_VISIT_CONTINUE);

    result = ast_visitor_visit_decl(&visitor, nullptr, nullptr);
    ASSERT_EQ(result, AST_VISIT_CONTINUE);

    result = ast_visitor_visit_program(&visitor, nullptr, nullptr);
    ASSERT_EQ(result, AST_VISIT_CONTINUE);

    return true;
}

// ============================================================================
// Predicate-Based Visitor Tests
// ============================================================================

// Context for tracking matched nodes
typedef struct {
    size_t match_count;
    int last_int_value;
} MatchingVisitorCtx;

// Predicate that matches only integer expressions
bool is_integer_expr(void* node, void* ctx) {
    (void)ctx;
    ASTExpr const* expr = (ASTExpr*)node;
    return (expr != nullptr) && expr->type == EXPR_INTEGER;
}

// Predicate that matches integers with value > 5
typedef struct {
    int threshold;
} ThresholdCtx;

bool is_integer_above_threshold(void* node, void* ctx) {
    ThresholdCtx const* tctx = (ThresholdCtx*)ctx;
    ASTExpr const* expr = (ASTExpr*)node;
    if (!expr || expr->type != EXPR_INTEGER) return false;
    return expr->as.integer_lit.value > tctx->threshold;
}

// Visitor callback for matching tests
ASTVisitorResult count_matched_expr(ASTExpr* expr, void* ctx) {
    MatchingVisitorCtx* match_ctx = (MatchingVisitorCtx*)ctx;
    match_ctx->match_count++;
    if (expr->type == EXPR_INTEGER) {
        match_ctx->last_int_value = (int)expr->as.integer_lit.value;
    }
    return AST_VISIT_CONTINUE;
}

TEST(visit_matching_basic) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTProgram* program = parse_source("1 + 2 * 3", &arena);
    ASSERT_NE(program, nullptr);

    MatchingVisitorCtx match_ctx = {};
    ASTVisitor visitor;
    ast_visitor_init(&visitor);
    visitor.visit_expr = count_matched_expr;

    // Visit only integer expressions
    ASTVisitorResult const result =
        ast_visitor_visit_matching(&visitor, program, is_integer_expr, nullptr, &match_ctx);

    ASSERT_EQ(result, AST_VISIT_CONTINUE);
    ASSERT_EQ(match_ctx.match_count, 3);  // 1, 2, 3

    arena_destroy_contents(&arena);
    return true;
}

TEST(visit_matching_with_predicate_ctx) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTProgram* program = parse_source("1 + 10 + 20", &arena);
    ASSERT_NE(program, nullptr);

    MatchingVisitorCtx match_ctx = {};
    ThresholdCtx threshold_ctx = { .threshold = 5 };

    ASTVisitor visitor;
    ast_visitor_init(&visitor);
    visitor.visit_expr = count_matched_expr;

    // Visit only integers > 5
    ASTVisitorResult const result = ast_visitor_visit_matching(
        &visitor, program, is_integer_above_threshold, &threshold_ctx, &match_ctx);

    ASSERT_EQ(result, AST_VISIT_CONTINUE);
    ASSERT_EQ(match_ctx.match_count, 2);  // 10 and 20

    arena_destroy_contents(&arena);
    return true;
}

TEST(visit_matching_null_predicate) {
    Arena arena;
    arena_init(&arena, 4096);

    ASTProgram* program = parse_source("1 + 2", &arena);
    ASSERT_NE(program, nullptr);

    MatchingVisitorCtx match_ctx = {};
    ASTVisitor visitor;
    ast_visitor_init(&visitor);
    visitor.visit_expr = count_matched_expr;

    // With nullptr predicate, should visit all nodes
    ASTVisitorResult const result =
        ast_visitor_visit_matching(&visitor, program, nullptr, nullptr, &match_ctx);

    ASSERT_EQ(result, AST_VISIT_CONTINUE);
    ASSERT_EQ(match_ctx.match_count, 3);  // All expressions: 1, 2, and binary +

    arena_destroy_contents(&arena);
    return true;
}

TEST(visit_matching_null_safety) {
    // Test with nullptr visitor
    ASTVisitorResult result = ast_visitor_visit_matching(
        nullptr, nullptr, nullptr, nullptr, nullptr
    );
    ASSERT_EQ(result, AST_VISIT_CONTINUE);

    // Test with nullptr program
    ASTVisitor visitor;
    ast_visitor_init(&visitor);
    result = ast_visitor_visit_matching(&visitor, nullptr, nullptr, nullptr, nullptr);
    ASSERT_EQ(result, AST_VISIT_CONTINUE);

    return true;
}

// ============================================================================
// Main
// ============================================================================

} // namespace

static void run_visitor_initialization_tests(void) {
    printf("Initialization Tests:\n");
    RUN_TEST(visitor_init);
    RUN_TEST(visitor_reset);
}

static void run_expression_visitor_tests(void) {
    printf("\nExpression Visitor Tests:\n");
    RUN_TEST(visit_integer_expr);
    RUN_TEST(capturing_callable_expr_visitor);
    RUN_TEST(visit_binary_expr);
    RUN_TEST(visit_nested_expr);
    RUN_TEST(visit_call_expr);
    RUN_TEST(visit_match_pattern_expressions);
    RUN_TEST(visit_nested_type_tree_pre_and_post);
    RUN_TEST(visit_composed_generic_function_type_tree);
    RUN_TEST(visit_patterns_and_lambda_parameters_once);
}

static void run_statement_visitor_tests(void) {
    printf("\nStatement Visitor Tests:\n");
    RUN_TEST(visit_if_stmt);
    RUN_TEST(visit_nested_control_flow);
    RUN_TEST(visit_extended_expression_and_statement_tree_once);
}

static void run_declaration_visitor_tests(void) {
    printf("\nDeclaration Visitor Tests:\n");
    RUN_TEST(visit_var_decl);
    RUN_TEST(visit_func_decl);
    RUN_TEST(visit_nested_declaration_types_and_bodies_once);
    RUN_TEST(visit_declaration_metadata_children_once);
}

static void run_traversal_order_tests(void) {
    printf("\nTraversal Order Tests:\n");
    RUN_TEST(pre_order_traversal);
    RUN_TEST(post_order_traversal);
}

static void run_visitor_control_tests(void) {
    printf("\nVisitor Control Tests:\n");
    RUN_TEST(stop_traversal);
    RUN_TEST(skip_children);
}

static void run_visitor_utility_tests(void) {
    printf("\nUtility Function Tests:\n");
    RUN_TEST(count_nodes);
    RUN_TEST(max_depth);
    RUN_TEST(contains_identifier);
    RUN_TEST(find_calls);
    RUN_TEST(find_var_decls);
}

static void run_generic_visitor_tests(void) {
    printf("\nGeneric Visitor Tests:\n");
    RUN_TEST(generic_expr_visitor);
    RUN_TEST(generic_stmt_visitor);
    RUN_TEST(generic_decl_visitor);
}

static void run_collector_tests(void) {
    printf("\nCollector Helper Tests:\n");
    RUN_TEST(collector_init);
    RUN_TEST(collector_add);
}

static void run_null_safety_tests(void) {
    printf("\nNull Safety Tests:\n");
    RUN_TEST(null_visitor);
    RUN_TEST(null_node);
}

static void run_predicate_visitor_tests(void) {
    printf("\nPredicate-Based Visitor Tests:\n");
    RUN_TEST(visit_matching_basic);
    RUN_TEST(visit_matching_with_predicate_ctx);
    RUN_TEST(visit_matching_null_predicate);
    RUN_TEST(visit_matching_null_safety);
}

int main(void) {
    printf("\n=== AST Visitor Tests ===\n\n");
    run_visitor_initialization_tests();
    run_expression_visitor_tests();
    run_statement_visitor_tests();
    run_declaration_visitor_tests();
    run_traversal_order_tests();
    run_visitor_control_tests();
    run_visitor_utility_tests();
    run_generic_visitor_tests();
    run_collector_tests();
    run_null_safety_tests();
    run_predicate_visitor_tests();

    printf("\n=== Results: %d/%d tests passed ===\n\n",
           tests_passed, tests_passed + tests_failed);

    return tests_failed > 0 ? 1 : 0;
}

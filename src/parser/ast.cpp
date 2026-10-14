/**
 * @file ast.c
 * @brief AST node creation and utility functions
 */

#include "vj/arena.hpp"
#include "vj/ast.hpp"
#include "vj/lexer/token.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#include "vj/token.hpp"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "vj/parser/ast_print_impl.hpp"
#include "vj/parser/token_view.hpp"

namespace vj::parser {

using vj::lexer::TokenType;

// ============================================================================
// Printing (for debugging)
// ============================================================================

static void print_indent(int indent) {
    for (int i = 0; i < indent; i++) {
        printf("  ");
    }
}

static const char* token_type_to_op(ParserTokenKind type) {
    switch (type) {
        case TokenType::PLUS:
            return "+";
        case TokenType::MINUS:
            return "-";
        case TokenType::STAR:
            return "*";
        case TokenType::SLASH:
            return "/";
        case TokenType::MODULO:
            return "%";
        case TokenType::POWER:
            return "**";
        case TokenType::EQUAL:
            return "==";
        case TokenType::NOT_EQUAL:
            return "!=";
        case TokenType::LESS:
            return "<";
        case TokenType::GREATER:
            return ">";
        case TokenType::LESS_EQUAL:
            return "<=";
        case TokenType::GREATER_EQUAL:
            return ">=";
        case TokenType::AND:
            return "&&";
        case TokenType::OR:
            return "||";
        case TokenType::NOT:
            return "!";
        case TokenType::ASSIGN:
            return "=";
        case TokenType::PLUS_ASSIGN:
            return "+=";
        case TokenType::MINUS_ASSIGN:
            return "-=";
        case TokenType::STAR_ASSIGN:
            return "*=";
        case TokenType::SLASH_ASSIGN:
            return "/=";
        case TokenType::BIT_AND:
            return "&";
        case TokenType::BIT_OR:
            return "|";
        case TokenType::BIT_XOR:
            return "^";
        case TokenType::BIT_NOT:
            return "~";
        case TokenType::LEFT_SHIFT:
            return "<<";
        case TokenType::RIGHT_SHIFT:
            return ">>";
        default:
            return "?";
    }
}

static void ast_print_expr_call(const ASTExpr* expr, int indent) {
    printf("Call (type_args: %zu, args: %zu)\n", expr->as.call.type_arg_count,
           expr->as.call.arg_count);
    print_indent(indent + 1);
    printf("callee:\n");
    ast_print_expr_impl(expr->as.call.callee, indent + 2);
    for (size_t i = 0; i < expr->as.call.type_arg_count; i++) {
        print_indent(indent + 1);
        printf("type_arg[%zu]: <type>\n", i);
    }
    for (size_t i = 0; i < expr->as.call.arg_count; i++) {
        print_indent(indent + 1);
        printf("arg[%zu]:\n", i);
        ast_print_expr_impl(expr->as.call.arguments[i], indent + 2);
    }
}

static void ast_print_expr_struct(const ASTExpr* expr, int indent) {
    printf("StructLit(%.*s, fields: %zu)\n", (int)expr->as.struct_lit.type_name_length,
           expr->as.struct_lit.type_name, expr->as.struct_lit.field_count);
    for (size_t i = 0; i < expr->as.struct_lit.field_count; i++) {
        print_indent(indent + 1);
        printf("%.*s:\n", (int)expr->as.struct_lit.fields[i].name_length,
               expr->as.struct_lit.fields[i].name);
        ast_print_expr_impl(expr->as.struct_lit.fields[i].value, indent + 2);
    }
}

static void ast_print_expr_lambda(const ASTExpr* expr, int indent) {
    printf("Lambda (params: %zu, %s)\n", expr->as.lambda.param_count,
           expr->as.lambda.is_expression ? "expression" : "block");
    for (size_t i = 0; i < expr->as.lambda.param_count; i++) {
        print_indent(indent + 1);
        printf("param[%zu]: %.*s", i, (int)expr->as.lambda.params[i].name_length,
               expr->as.lambda.params[i].name);
        if (expr->as.lambda.params[i].type_name) {
            printf(": %.*s", (int)expr->as.lambda.params[i].type_name_length,
                   expr->as.lambda.params[i].type_name);
        }
        if (expr->as.lambda.params[i].is_variadic) printf(" (variadic)");
        printf("\n");
    }
    print_indent(indent + 1);
    printf("body:\n");
    if (expr->as.lambda.is_expression) {
        ast_print_expr_impl(expr->as.lambda.body_expr, indent + 2);
    } else {
        ast_print_stmt_impl(expr->as.lambda.body_block, indent + 2);
    }
}

static void ast_print_expr_interpolated(const ASTExpr* expr, int indent) {
    printf("InterpolatedString (parts: %zu)\n", expr->as.interpolated.part_count);
    for (size_t i = 0; i < expr->as.interpolated.part_count; i++) {
        print_indent(indent + 1);
        if (expr->as.interpolated.parts[i].is_literal) {
            printf("StringPart(\"%.*s\")\n",
                   (int)expr->as.interpolated.parts[i].as.string.length,
                   expr->as.interpolated.parts[i].as.string.value);
        } else {
            printf("ExprPart:\n");
            ast_print_expr_impl(expr->as.interpolated.parts[i].as.expr, indent + 2);
        }
    }
}

static void ast_print_expr_comptime(const ASTExpr* expr, int indent) {
    if (expr->as.comptime.is_block) {
        printf("ComptimeBlock\n");
        print_indent(indent + 1);
        printf("body:\n");
        ast_print_stmt_impl(expr->as.comptime.block, indent + 2);
    } else {
        printf("ComptimeExpr\n");
        print_indent(indent + 1);
        printf("expr:\n");
        ast_print_expr_impl(expr->as.comptime.expr, indent + 2);
    }
}

void ast_print_expr_impl(const ASTExpr* expr, int indent) {
    if (!expr) {
        print_indent(indent);
        printf("(null)\n");
        return;
    }

    print_indent(indent);

    switch (expr->type) {
        case EXPR_INTEGER:
            printf("Integer(%lld)\n", expr->as.integer_lit.value);
            break;

        case EXPR_FLOAT:
            printf("Float(%f)\n", expr->as.float_lit.value);
            break;

        case EXPR_STRING:
            printf("String(\"%.*s\")\n", (int)expr->as.string_lit.length,
                   expr->as.string_lit.value);
            break;

        case EXPR_INTERPOLATED:
            ast_print_expr_interpolated(expr, indent);
            break;

        case EXPR_BOOL:
            printf("Bool(%s)\n", expr->as.bool_lit.value ? "true" : "false");
            break;

        case EXPR_NULL:
            printf("Null\n");
            break;

        case EXPR_IDENTIFIER:
            printf("Identifier(%.*s)\n", (int)expr->as.identifier.length, expr->as.identifier.name);
            break;

        case EXPR_BINARY:
            printf("Binary(%s)\n", token_type_to_op(expr->as.binary.op));
            ast_print_expr_impl(expr->as.binary.left, indent + 1);
            ast_print_expr_impl(expr->as.binary.right, indent + 1);
            break;

        case EXPR_UNARY:
            printf("Unary(%s%s)\n", expr->as.unary.prefix ? "prefix " : "postfix ",
                   token_type_to_op(expr->as.unary.op));
            ast_print_expr_impl(expr->as.unary.operand, indent + 1);
            break;

        case EXPR_TERNARY:
            printf("Ternary\n");
            print_indent(indent + 1);
            printf("condition:\n");
            ast_print_expr_impl(expr->as.ternary.condition, indent + 2);
            print_indent(indent + 1);
            printf("then:\n");
            ast_print_expr_impl(expr->as.ternary.then_expr, indent + 2);
            print_indent(indent + 1);
            printf("else:\n");
            ast_print_expr_impl(expr->as.ternary.else_expr, indent + 2);
            break;

        case EXPR_GROUPING:
            printf("Grouping\n");
            ast_print_expr_impl(expr->as.grouping.expr, indent + 1);
            break;

        case EXPR_CALL:
            ast_print_expr_call(expr, indent);
            break;

        case EXPR_INDEX:
            printf("Index\n");
            print_indent(indent + 1);
            printf("array:\n");
            ast_print_expr_impl(expr->as.index.array, indent + 2);
            print_indent(indent + 1);
            printf("index:\n");
            ast_print_expr_impl(expr->as.index.index, indent + 2);
            break;

        case EXPR_MEMBER:
            printf("Member(.%.*s)\n", (int)expr->as.member.member_length, expr->as.member.member);
            ast_print_expr_impl(expr->as.member.object, indent + 1);
            break;

        case EXPR_ARRAY:
            printf("Array (elements: %zu)\n", expr->as.array.count);
            for (size_t i = 0; i < expr->as.array.count; i++) {
                ast_print_expr_impl(expr->as.array.elements[i], indent + 1);
            }
            break;

        case EXPR_TUPLE:
            printf("Tuple (elements: %zu)\n", expr->as.array.count);
            for (size_t i = 0; i < expr->as.array.count; i++) {
                ast_print_expr_impl(expr->as.array.elements[i], indent + 1);
            }
            break;

        case EXPR_STRUCT:
            ast_print_expr_struct(expr, indent);
            break;

        case EXPR_ASSIGNMENT:
            printf("Assignment(%s)\n", token_type_to_op(expr->as.assign.op));
            print_indent(indent + 1);
            printf("target:\n");
            ast_print_expr_impl(expr->as.assign.target, indent + 2);
            print_indent(indent + 1);
            printf("value:\n");
            ast_print_expr_impl(expr->as.assign.value, indent + 2);
            break;

        case EXPR_LAMBDA:
            ast_print_expr_lambda(expr, indent);
            break;

        case EXPR_COMPTIME:
            ast_print_expr_comptime(expr, indent);
            break;

        case EXPR_MACRO_CALL:
            printf("MacroCall(@%.*s, args: %zu)\n", (int)expr->as.macro_call.name_length,
                   expr->as.macro_call.name, expr->as.macro_call.arg_count);
            for (size_t i = 0; i < expr->as.macro_call.arg_count; i++) {
                print_indent(indent + 1);
                printf("arg[%zu]:\n", i);
                ast_print_expr_impl(expr->as.macro_call.args[i], indent + 2);
            }
            break;
        default:
            break;
    }
}

void ast_print_stmt_impl(const ASTStmt* stmt, int indent) {
    if (!stmt) {
        print_indent(indent);
        printf("(null)\n");
        return;
    }

    print_indent(indent);

    switch (stmt->type) {
        case STMT_EXPRESSION:
            printf("ExprStmt\n");
            ast_print_expr_impl(stmt->as.expression.expr, indent + 1);
            break;

        case STMT_BLOCK:
            printf("Block (stmts: %zu)\n", stmt->as.block.count);
            for (size_t i = 0; i < stmt->as.block.count; i++) {
                ast_print_stmt_impl(stmt->as.block.statements[i], indent + 1);
            }
            break;

        case STMT_IF:
            printf("If\n");
            print_indent(indent + 1);
            printf("condition:\n");
            ast_print_expr_impl(stmt->as.if_stmt.condition, indent + 2);
            print_indent(indent + 1);
            printf("then:\n");
            ast_print_stmt_impl(stmt->as.if_stmt.then_branch, indent + 2);
            if (stmt->as.if_stmt.else_branch) {
                print_indent(indent + 1);
                printf("else:\n");
                ast_print_stmt_impl(stmt->as.if_stmt.else_branch, indent + 2);
            }
            break;

        case STMT_WHILE:
            printf("While\n");
            print_indent(indent + 1);
            printf("condition:\n");
            ast_print_expr_impl(stmt->as.while_stmt.condition, indent + 2);
            print_indent(indent + 1);
            printf("body:\n");
            ast_print_stmt_impl(stmt->as.while_stmt.body, indent + 2);
            break;

        case STMT_FOR:
            printf("For\n");
            if (stmt->as.for_stmt.init) {
                print_indent(indent + 1);
                printf("init:\n");
                ast_print_stmt_impl(stmt->as.for_stmt.init, indent + 2);
            }
            if (stmt->as.for_stmt.condition) {
                print_indent(indent + 1);
                printf("condition:\n");
                ast_print_expr_impl(stmt->as.for_stmt.condition, indent + 2);
            }
            if (stmt->as.for_stmt.increment) {
                print_indent(indent + 1);
                printf("increment:\n");
                ast_print_expr_impl(stmt->as.for_stmt.increment, indent + 2);
            }
            print_indent(indent + 1);
            printf("body:\n");
            ast_print_stmt_impl(stmt->as.for_stmt.body, indent + 2);
            break;

        case STMT_RETURN:
            printf("Return\n");
            if (stmt->as.return_stmt.value) {
                ast_print_expr_impl(stmt->as.return_stmt.value, indent + 1);
            }
            break;

        case STMT_BREAK:
            printf("Break\n");
            break;

        case STMT_CONTINUE:
            printf("Continue\n");
            break;

        case STMT_EMPTY:
            printf("Empty\n");
            break;

        case STMT_COMPTIME:
            printf("ComptimeStmt\n");
            print_indent(indent + 1);
            printf("body:\n");
            ast_print_stmt_impl(stmt->as.comptime.body, indent + 2);
            break;

        default:
            printf("Stmt(%d) [unhandled]\n", (int)stmt->type);
            break;
    }
}

void ast_print_decl_impl(const ASTDecl* decl, int indent) {
    if (!decl) {
        print_indent(indent);
        printf("(null)\n");
        return;
    }

    print_indent(indent);

    switch (decl->type) {
        case DECL_VARIABLE:
            printf("VarDecl(%.*s, %s)\n", (int)decl->as.var.name_length, decl->as.var.name,
                   decl->as.var.is_mutable ? "mut" : "let");
            if (decl->as.var.initializer) {
                print_indent(indent + 1);
                printf("init:\n");
                ast_print_expr_impl(decl->as.var.initializer, indent + 2);
            }
            break;

        case DECL_FUNCTION:
            if (decl->as.func.is_operator) {
                printf("OperatorDecl(%s, params: %zu)\n",
                       vj::lexer::token_type_name_impl(decl->as.func.operator_token).data(),
                       decl->as.func.param_count);
            } else {
                printf("FuncDecl(%.*s, params: %zu)\n", (int)decl->as.func.name_length,
                       decl->as.func.name, decl->as.func.param_count);
            }
            for (size_t i = 0; i < decl->as.func.param_count; i++) {
                print_indent(indent + 1);
                printf("param[%zu]: %.*s\n", i, (int)decl->as.func.params[i].name_length,
                       decl->as.func.params[i].name);
            }
            print_indent(indent + 1);
            printf("body:\n");
            ast_print_stmt_impl(decl->as.func.body, indent + 2);
            break;

        case DECL_STRUCT:
            printf("StructDecl(%.*s, type_params: %zu, fields: %zu, methods: %zu, accessors: %zu)\n",
                   (int)decl->as.struct_decl.name_length, decl->as.struct_decl.name,
                   decl->as.struct_decl.type_param_count, decl->as.struct_decl.field_count,
                   decl->as.struct_decl.method_count, decl->as.struct_decl.accessor_count);
            for (size_t i = 0; i < decl->as.struct_decl.type_param_count; i++) {
                print_indent(indent + 1);
                printf("type_param[%zu]: %.*s\n", i,
                       (int)decl->as.struct_decl.type_params[i].name_length,
                       decl->as.struct_decl.type_params[i].name);
            }
            for (size_t i = 0; i < decl->as.struct_decl.field_count; i++) {
                const ASTStructFieldDecl* field = &decl->as.struct_decl.fields[i];
                print_indent(indent + 1);
                printf("field[%zu]: %.*s%s%s%s\n", i, (int)field->name_length, field->name,
                       field->is_public ? " pub" : "", field->is_readonly ? " readonly" : "",
                       field->type_expr || field->type_name ? " typed" : "");
                if (field->default_value) {
                    print_indent(indent + 2);
                    printf("default:\n");
                    ast_print_expr_impl(field->default_value, indent + 3);
                }
            }
            for (size_t i = 0; i < decl->as.struct_decl.method_count; i++) {
                print_indent(indent + 1);
                printf("method[%zu]:\n", i);
                ast_print_decl_impl(decl->as.struct_decl.methods[i], indent + 2);
            }
            for (size_t i = 0; i < decl->as.struct_decl.accessor_count; i++) {
                const ASTPropertyAccessor* accessor = &decl->as.struct_decl.accessors[i];
                print_indent(indent + 1);
                printf("accessor[%zu]: %s %.*s%s\n", i,
                       accessor->is_getter ? "get" : "set", (int)accessor->name_length,
                       accessor->name, accessor->return_type || accessor->param ? " typed" : "");
                if (accessor->body) {
                    ast_print_stmt_impl(accessor->body, indent + 2);
                }
            }
            break;

        case DECL_MACRO:
            printf("MacroDecl(%.*s, params: %zu)\n", (int)decl->as.macro.name_length,
                   decl->as.macro.name, decl->as.macro.param_count);
            for (size_t i = 0; i < decl->as.macro.param_count; i++) {
                print_indent(indent + 1);
                printf("param[%zu]: %.*s\n", i, (int)decl->as.macro.params[i].name_length,
                       decl->as.macro.params[i].name);
            }
            print_indent(indent + 1);
            printf("body:\n");
            ast_print_stmt_impl(decl->as.macro.body, indent + 2);
            break;

        case DECL_DESTRUCTURE:
            printf("DestructDecl(pattern-kind: %d, %s)\n",
                   decl->as.destruct.pattern
                       ? static_cast<int>(decl->as.destruct.pattern->kind)
                       : -1,
                   decl->as.destruct.is_mutable ? "mut" : "let");
            if (decl->as.destruct.initializer) {
                print_indent(indent + 1);
                printf("init:\n");
                ast_print_expr_impl(decl->as.destruct.initializer, indent + 2);
            }
            break;

        default:
            printf("Decl(%d) [unhandled]\n", (int)decl->type);
            break;
    }
}

void ast_print_impl(const ASTProgram* program) {
    if (!program) {
        printf("(null program)\n");
        return;
    }

    printf("Program\n");
    printf("  declarations: %zu\n", program->decl_count);
    for (size_t i = 0; i < program->decl_count; i++) {
        ast_print_decl_impl(program->declarations[i], 2);
    }

    printf("  statements: %zu\n", program->stmt_count);
    for (size_t i = 0; i < program->stmt_count; i++) {
        ast_print_stmt_impl(program->statements[i], 2);
    }
}

}  // namespace vj::parser
#include "vj/ast.hpp"

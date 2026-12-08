#include "vj/ast.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#include "vj/parser/ast_type_names_impl.hpp"

namespace vj::parser {

const char* ast_expr_type_name_impl(ASTExprType type) {
    switch (type) {
        case EXPR_INTEGER: return "INTEGER";
        case EXPR_FLOAT: return "FLOAT";
        case EXPR_STRING: return "STRING";
        case EXPR_INTERPOLATED: return "INTERPOLATED";
        case EXPR_BOOL: return "BOOL";
        case EXPR_NULL: return "NULL";
        case EXPR_IDENTIFIER: return "IDENTIFIER";
        case EXPR_BINARY: return "BINARY";
        case EXPR_UNARY: return "UNARY";
        case EXPR_TERNARY: return "TERNARY";
        case EXPR_GROUPING: return "GROUPING";
        case EXPR_CALL: return "CALL";
        case EXPR_INDEX: return "INDEX";
        case EXPR_MEMBER: return "MEMBER";
        case EXPR_SCOPE_ACCESS: return "SCOPE_ACCESS";
        case EXPR_ARRAY: return "ARRAY";
        case EXPR_TUPLE: return "TUPLE";
        case EXPR_STRUCT: return "STRUCT";
        case EXPR_OBJECT: return "OBJECT";
        case EXPR_ASSIGNMENT: return "ASSIGNMENT";
        case EXPR_DESTRUCT_ASSIGN: return "DESTRUCT_ASSIGN";
        case EXPR_LAMBDA: return "LAMBDA";
        case EXPR_COMPTIME: return "COMPTIME";
        case EXPR_MACRO_CALL: return "MACRO_CALL";
        case EXPR_MATCH: return "MATCH";
        case EXPR_CAST: return "CAST";
        default: return "UNKNOWN";
    }
}

const char* ast_stmt_type_name_impl(ASTStmtType type) {
    switch (type) {
        case STMT_EXPRESSION: return "EXPRESSION";
        case STMT_BLOCK: return "BLOCK";
        case STMT_IF: return "IF";
        case STMT_WHILE: return "WHILE";
        case STMT_FOR: return "FOR";
        case STMT_RETURN: return "RETURN";
        case STMT_THROW: return "THROW";
        case STMT_DEFER: return "DEFER";
        case STMT_BREAK: return "BREAK";
        case STMT_CONTINUE: return "CONTINUE";
        case STMT_EMPTY: return "EMPTY";
        case STMT_COMPTIME: return "COMPTIME";
        case STMT_DECL: return "DECL";
        case STMT_TRY: return "TRY";
        default: return "UNKNOWN";
    }
}

const char* ast_decl_type_name_impl(ASTDeclType type) {
    switch (type) {
        case DECL_VARIABLE: return "VARIABLE";
        case DECL_FUNCTION: return "FUNCTION";
        case DECL_STRUCT: return "STRUCT";
        case DECL_ENUM: return "ENUM";
        case DECL_INTERFACE: return "INTERFACE";
        case DECL_IMPL: return "IMPL";
        case DECL_TYPE_ALIAS: return "TYPE_ALIAS";
        case DECL_DESTRUCTURE: return "DESTRUCTURE";
        case DECL_MACRO: return "MACRO";
        case DECL_IMPORT: return "IMPORT";
        case DECL_EXPORT: return "EXPORT";
        case DECL_MODULE: return "MODULE";
        default: return "UNKNOWN";
    }
}

}  // namespace vj::parser

#pragma once

/**
 * @file ast_factory.hpp
 * @brief C++20 AST construction entry points using canonical token/location types.
 */

#include "vj/ast.hpp"
#include "vj/parser/token_view.hpp"

namespace vj::parser {

ASTExpr* make_binary_expr(Arena* arena, ASTExpr* left, ASTTokenKind op,
                          ASTExpr* right, ParserTokenLocation location);
ASTExpr* make_unary_expr(Arena* arena, ASTTokenKind op, ASTExpr* operand,
                         bool prefix, ParserTokenLocation location);
ASTExpr* make_assign_expr(Arena* arena, ASTExpr* target, ASTTokenKind op,
                          ASTExpr* value, ParserTokenLocation location);

}  // namespace vj::parser

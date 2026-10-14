#pragma once

/** @file ast_literal_view.hpp @brief C++20 typed literal AST constructors. */

#include "vj/ast.hpp"
#include "vj/parser/token_view.hpp"

ASTExpr* ast_integer_lit(Arena* arena, long long value,
                         vj::parser::ParserTokenLocation location);
ASTExpr* ast_float_lit(Arena* arena, double value,
                       vj::parser::ParserTokenLocation location);
ASTExpr* ast_string_lit(Arena* arena, const char* value, size_t length,
                        vj::parser::ParserTokenLocation location);
ASTExpr* ast_bool_lit(Arena* arena, bool value,
                      vj::parser::ParserTokenLocation location);
ASTExpr* ast_null_lit(Arena* arena, vj::parser::ParserTokenLocation location);
ASTExpr* ast_identifier(Arena* arena, const char* name, size_t length,
                        vj::parser::ParserTokenLocation location);

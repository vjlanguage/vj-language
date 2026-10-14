#pragma once

/** @file ast_expr_view.hpp @brief C++20 typed AST expression constructors. */

#include "vj/ast.hpp"
#include "vj/parser/token_view.hpp"

ASTExpr* ast_binary_expr(Arena* arena, ASTExpr* left, ASTTokenKind op,
                         ASTExpr* right, vj::parser::ParserTokenLocation location);
ASTExpr* ast_unary_expr(Arena* arena, ASTTokenKind op, ASTExpr* operand, bool prefix,
                        vj::parser::ParserTokenLocation location);
ASTExpr* ast_assign_expr(Arena* arena, ASTExpr* target, ASTTokenKind op,
                         ASTExpr* value, vj::parser::ParserTokenLocation location);
ASTExpr* ast_interpolated_str(Arena* arena, ASTInterpPart* parts, size_t part_count,
                              vj::parser::ParserTokenLocation location);
ASTExpr* ast_ternary_expr(Arena* arena, ASTExpr* cond, ASTExpr* then_expr, ASTExpr* else_expr,
                          vj::parser::ParserTokenLocation location);
ASTExpr* ast_grouping_expr(Arena* arena, ASTExpr* inner,
                           vj::parser::ParserTokenLocation location);
ASTExpr* ast_call_expr(Arena* arena, ASTExpr* callee, ASTExpr** args, size_t arg_count,
                       vj::parser::ParserTokenLocation location);
ASTExpr* ast_call_expr_with_type_args(Arena* arena, ASTExpr* callee, ASTTypeExpr** type_args,
                                      size_t type_arg_count, ASTExpr** args, size_t arg_count,
                                      vj::parser::ParserTokenLocation location);
ASTExpr* ast_index_expr(Arena* arena, ASTExpr* array, ASTExpr* index,
                        vj::parser::ParserTokenLocation location);
ASTExpr* ast_member_expr(Arena* arena, ASTExpr* object, const char* member, size_t length,
                         vj::parser::ParserTokenLocation location);
ASTExpr* ast_scope_expr(Arena* arena, ASTExpr* object, const char* name, size_t length,
                        vj::parser::ParserTokenLocation location);
ASTExpr* ast_array_lit(Arena* arena, ASTExpr** elements, size_t count,
                       vj::parser::ParserTokenLocation location);
ASTExpr* ast_tuple_lit(Arena* arena, ASTExpr** elements, size_t count,
                       vj::parser::ParserTokenLocation location);
ASTExpr* ast_struct_lit(Arena* arena, const char* type_name, size_t type_name_length,
                        ASTStructField* fields, size_t field_count,
                        vj::parser::ParserTokenLocation location);
ASTExpr* ast_object_lit(Arena* arena, ASTStructField* fields, size_t field_count,
                        vj::parser::ParserTokenLocation location);
ASTExpr* ast_destruct_assign_expr(Arena* arena, ASTPattern* pattern, ASTExpr* value,
                                  vj::parser::ParserTokenLocation location);
ASTExpr* ast_lambda_expr(Arena* arena, ASTParam* params, size_t param_count, ASTExpr* body_expr,
                         ASTStmt* body_block, vj::parser::ParserTokenLocation location);
ASTExpr* ast_comptime_expr(Arena* arena, ASTExpr* expr, ASTStmt* block, bool is_block,
                           vj::parser::ParserTokenLocation location);
ASTExpr* ast_macro_call_expr(Arena* arena, const char* name, size_t len, ASTExpr** args,
                             size_t arg_count, vj::parser::ParserTokenLocation location);
ASTExpr* ast_match_expr(Arena* arena, ASTExpr* subject, ASTMatchArm* arms, size_t arm_count,
                        vj::parser::ParserTokenLocation location);
ASTExpr* ast_cast_expr(Arena* arena, ASTExpr* operand, ASTTypeExpr* target_type,
                       vj::parser::ParserTokenLocation location);

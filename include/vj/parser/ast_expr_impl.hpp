#pragma once

#include "vj/ast.hpp"
#include "vj/parser/token_view.hpp"

namespace vj::parser {

ASTExpr* ast_integer_lit_impl(Arena* arena, long long value, ParserTokenLocation loc);
ASTExpr* ast_float_lit_impl(Arena* arena, double value, ParserTokenLocation loc);
ASTExpr* ast_string_lit_impl(Arena* arena, const char* value, size_t length, ParserTokenLocation loc);
ASTExpr* ast_interpolated_str_impl(Arena* arena, ASTInterpPart* parts, size_t part_count, ParserTokenLocation loc);
ASTExpr* ast_bool_lit_impl(Arena* arena, bool value, ParserTokenLocation loc);
ASTExpr* ast_null_lit_impl(Arena* arena, ParserTokenLocation loc);
ASTExpr* ast_identifier_impl(Arena* arena, const char* name, size_t length, ParserTokenLocation loc);
ASTExpr* ast_binary_expr_impl(Arena* arena, ASTExpr* left, ASTTokenKind op, ASTExpr* right, ParserTokenLocation loc);
ASTExpr* ast_unary_expr_impl(Arena* arena, ASTTokenKind op, ASTExpr* operand, bool prefix, ParserTokenLocation loc);
ASTExpr* ast_ternary_expr_impl(Arena* arena, ASTExpr* cond, ASTExpr* then_e, ASTExpr* else_e, ParserTokenLocation loc);
ASTExpr* ast_grouping_expr_impl(Arena* arena, ASTExpr* inner, ParserTokenLocation loc);
ASTExpr* ast_call_expr_impl(Arena* arena, ASTExpr* callee, ASTExpr** args, size_t arg_count, ParserTokenLocation loc);
ASTExpr* ast_call_expr_with_type_args_impl(Arena* arena, ASTExpr* callee, ASTTypeExpr** type_args, size_t type_arg_count, ASTExpr** args, size_t arg_count, ParserTokenLocation loc);
ASTExpr* ast_index_expr_impl(Arena* arena, ASTExpr* array, ASTExpr* index, ParserTokenLocation loc);
ASTExpr* ast_member_expr_impl(Arena* arena, ASTExpr* object, const char* member, size_t len, ParserTokenLocation loc);
ASTExpr* ast_scope_expr_impl(Arena* arena, ASTExpr* object, const char* name, size_t len, ParserTokenLocation loc);
ASTExpr* ast_array_lit_impl(Arena* arena, ASTExpr** elements, size_t count, ParserTokenLocation loc);
ASTExpr* ast_tuple_lit_impl(Arena* arena, ASTExpr** elements, size_t count, ParserTokenLocation loc);
ASTExpr* ast_struct_lit_impl(Arena* arena, const char* type_name, size_t type_name_length, ASTStructField* fields, size_t field_count, ParserTokenLocation loc);
ASTExpr* ast_object_lit_impl(Arena* arena, ASTStructField* fields, size_t field_count, ParserTokenLocation loc);
ASTExpr* ast_assign_expr_impl(Arena* arena, ASTExpr* target, ASTTokenKind op, ASTExpr* value, ParserTokenLocation loc);
ASTExpr* ast_destruct_assign_expr_impl(Arena* arena, ASTPattern* pattern, ASTExpr* value, ParserTokenLocation loc);
ASTExpr* ast_lambda_expr_impl(Arena* arena, ASTParam* params, size_t param_count, ASTExpr* body_expr, ASTStmt* body_block, ParserTokenLocation loc);
ASTExpr* ast_comptime_expr_impl(Arena* arena, ASTExpr* expr, ASTStmt* block, bool is_block, ParserTokenLocation loc);
ASTExpr* ast_macro_call_expr_impl(Arena* arena, const char* name, size_t len, ASTExpr** args, size_t arg_count, ParserTokenLocation loc);
ASTExpr* ast_match_expr_impl(Arena* arena, ASTExpr* subject, ASTMatchArm* arms, size_t arm_count, ParserTokenLocation loc);
ASTExpr* ast_cast_expr_impl(Arena* arena, ASTExpr* operand, ASTTypeExpr* target_type, ParserTokenLocation loc);

}  // namespace vj::parser

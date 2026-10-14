#pragma once

#include "vj/ast.hpp"
#include "vj/parser/token_view.hpp"

namespace vj::parser {

ASTTypeExpr* ast_type_primitive_impl(Arena* arena, const char* name, size_t len, ParserTokenLocation loc);
ASTTypeExpr* ast_type_named_impl(Arena* arena, const char* name, size_t len, ParserTokenLocation loc);
ASTTypeExpr* ast_type_generic_param_impl(Arena* arena, const char* name, size_t len, ParserTokenLocation loc);
void ast_bind_generic_type_params_impl(ASTTypeExpr* type, ASTTypeParam* params, size_t param_count);
void ast_bind_generic_type_param_metadata_impl(ASTTypeParam* params, size_t param_count);
void ast_bind_generic_type_param_metadata_in_scope_impl(ASTTypeParam* params, size_t param_count, ASTTypeParam* outer_params, size_t outer_param_count);
void ast_bind_generic_type_params_to_decl_impl(ASTDecl* decl, ASTTypeParam* params, size_t param_count);
ASTTypeExpr* ast_type_applied_impl(Arena* arena, ASTTypeExpr* base, ASTTypeExpr** type_args, size_t arg_count, ParserTokenLocation loc);
ASTTypeExpr* ast_type_array_impl(Arena* arena, ASTTypeExpr* element_type, ParserTokenLocation loc);
ASTTypeExpr* ast_type_fixed_array_impl(Arena* arena, ASTTypeExpr* element_type, int64_t size, ParserTokenLocation loc);
ASTTypeExpr* ast_type_function_impl(Arena* arena, ASTTypeExpr** param_types, size_t param_count, ASTTypeExpr* return_type, bool is_variadic, ParserTokenLocation loc, const char** param_names, size_t* param_name_lengths);
ASTTypeExpr* ast_type_nullable_impl(Arena* arena, ASTTypeExpr* inner, ParserTokenLocation loc);
ASTTypeExpr* ast_type_union_impl(Arena* arena, ASTTypeExpr** members, size_t count, ParserTokenLocation loc);
ASTTypeExpr* ast_type_pointer_expr_impl(Arena* arena, ASTTypeExpr* pointee, ParserTokenLocation loc);
ASTTypeExpr* ast_type_reference_expr_impl(Arena* arena, ASTTypeExpr* referenced, ParserTokenLocation loc);
ASTTypeParam* ast_type_param_impl(Arena* arena, const char* name, size_t len, ASTTypeExpr* constraint, ASTTypeExpr* default_type);

}  // namespace vj::parser

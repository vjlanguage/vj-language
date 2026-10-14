#pragma once

#include "vj/ast.hpp"
#include "vj/parser/token_view.hpp"

namespace vj::parser {

ASTDecl* ast_macro_decl_impl(Arena* arena, const char* name, size_t name_len, ASTParam* params, size_t param_count, ASTStmt* body, ParserTokenLocation loc);
ASTDecl* ast_enum_decl_impl(Arena* arena, const char* name, size_t name_len, ASTTypeParam* type_params, size_t type_param_count, ASTEnumVariant* variants, size_t variant_count, ParserTokenLocation loc);
ASTDecl* ast_impl_decl_impl(Arena* arena, const char* type_name, size_t type_name_len, ASTTypeParam* type_params, size_t type_param_count, ASTTypeExpr* target_type, const char* interface_name, size_t interface_name_len, ASTTypeExpr* interface_type, ASTDecl** methods, size_t method_count, ParserTokenLocation loc);
ASTDecl* ast_interface_decl_impl(Arena* arena, const char* name, size_t name_len, ASTTypeParam* type_params, size_t type_param_count, ASTTypeExpr** base_interfaces, size_t base_count, ASTInterfaceMethod* methods, size_t method_count, ASTInterfaceField* fields, size_t field_count, ParserTokenLocation loc);
ASTDecl* ast_type_alias_decl_impl(Arena* arena, const char* name, size_t name_len, ASTTypeParam* type_params, size_t type_param_count, ASTTypeExpr* aliased_type, ParserTokenLocation loc);
ASTDecl* ast_module_decl_impl(Arena* arena, const char* name, size_t name_len, ASTDecl** declarations, size_t decl_count, ParserTokenLocation loc);

}  // namespace vj::parser

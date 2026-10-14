#include "vj/ast.hpp"
#include "vj/parser/ast_type_impl.hpp"
#include "vj/parser/token_view.hpp"

ASTTypeExpr* ast_type_primitive(Arena* arena, const char* name, size_t len, Location loc) { return vj::parser::ast_type_primitive_impl(arena, name, len, vj::parser::ParserTokenLocation::from_legacy(loc)); }
ASTTypeExpr* ast_type_named(Arena* arena, const char* name, size_t len, Location loc) { return vj::parser::ast_type_named_impl(arena, name, len, vj::parser::ParserTokenLocation::from_legacy(loc)); }
ASTTypeExpr* ast_type_generic_param(Arena* arena, const char* name, size_t len, Location loc) { return vj::parser::ast_type_generic_param_impl(arena, name, len, vj::parser::ParserTokenLocation::from_legacy(loc)); }
void ast_bind_generic_type_params(ASTTypeExpr* type, ASTTypeParam* params, size_t count) { vj::parser::ast_bind_generic_type_params_impl(type, params, count); }
void ast_bind_generic_type_param_metadata(ASTTypeParam* params, size_t count) { vj::parser::ast_bind_generic_type_param_metadata_impl(params, count); }
void ast_bind_generic_type_param_metadata_in_scope(ASTTypeParam* params, size_t count, ASTTypeParam* outer, size_t outer_count) { vj::parser::ast_bind_generic_type_param_metadata_in_scope_impl(params, count, outer, outer_count); }
void ast_bind_generic_type_params_to_decl(ASTDecl* decl, ASTTypeParam* params, size_t count) { vj::parser::ast_bind_generic_type_params_to_decl_impl(decl, params, count); }
ASTTypeExpr* ast_type_applied(Arena* arena, ASTTypeExpr* base, ASTTypeExpr** args, size_t count, Location loc) { return vj::parser::ast_type_applied_impl(arena, base, args, count, vj::parser::ParserTokenLocation::from_legacy(loc)); }
ASTTypeExpr* ast_type_array(Arena* arena, ASTTypeExpr* element, Location loc) { return vj::parser::ast_type_array_impl(arena, element, vj::parser::ParserTokenLocation::from_legacy(loc)); }
ASTTypeExpr* ast_type_fixed_array(Arena* arena, ASTTypeExpr* element, int64_t size, Location loc) { return vj::parser::ast_type_fixed_array_impl(arena, element, size, vj::parser::ParserTokenLocation::from_legacy(loc)); }
ASTTypeExpr* ast_type_function(Arena* arena, ASTTypeExpr** params, size_t count, ASTTypeExpr* ret, bool variadic, Location loc, const char** names, size_t* lengths) { return vj::parser::ast_type_function_impl(arena, params, count, ret, variadic, vj::parser::ParserTokenLocation::from_legacy(loc), names, lengths); }
ASTTypeExpr* ast_type_nullable(Arena* arena, ASTTypeExpr* inner, Location loc) { return vj::parser::ast_type_nullable_impl(arena, inner, vj::parser::ParserTokenLocation::from_legacy(loc)); }
ASTTypeExpr* ast_type_union(Arena* arena, ASTTypeExpr** members, size_t count, Location loc) { return vj::parser::ast_type_union_impl(arena, members, count, vj::parser::ParserTokenLocation::from_legacy(loc)); }
ASTTypeExpr* ast_type_pointer_expr(Arena* arena, ASTTypeExpr* pointee, Location loc) { return vj::parser::ast_type_pointer_expr_impl(arena, pointee, vj::parser::ParserTokenLocation::from_legacy(loc)); }
ASTTypeExpr* ast_type_reference_expr(Arena* arena, ASTTypeExpr* referenced, Location loc) { return vj::parser::ast_type_reference_expr_impl(arena, referenced, vj::parser::ParserTokenLocation::from_legacy(loc)); }
ASTTypeParam* ast_type_param(Arena* arena, const char* name, size_t len, ASTTypeExpr* constraint, ASTTypeExpr* default_type) { return vj::parser::ast_type_param_impl(arena, name, len, constraint, default_type); }

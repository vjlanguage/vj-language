#include "vj/ast.hpp"
#include "vj/ast_expr_view.hpp"
#include "vj/ast_literal_view.hpp"
#include "vj/parser/ast_expr_impl.hpp"

#include "vj/parser/token_view.hpp"

ASTExpr* ast_integer_lit(Arena* a, long long v, Location l) { return vj::parser::ast_integer_lit_impl(a, v, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTExpr* ast_integer_lit(Arena* a, long long v, vj::parser::ParserTokenLocation l) { return vj::parser::ast_integer_lit_impl(a, v, l); }
ASTExpr* ast_float_lit(Arena* a, double v, Location l) { return vj::parser::ast_float_lit_impl(a, v, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTExpr* ast_float_lit(Arena* a, double v, vj::parser::ParserTokenLocation l) { return vj::parser::ast_float_lit_impl(a, v, l); }
ASTExpr* ast_string_lit(Arena* a, const char* v, size_t n, Location l) { return vj::parser::ast_string_lit_impl(a, v, n, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTExpr* ast_string_lit(Arena* a, const char* v, size_t n, vj::parser::ParserTokenLocation l) { return vj::parser::ast_string_lit_impl(a, v, n, l); }
ASTExpr* ast_interpolated_str(Arena* a, ASTInterpPart* p, size_t n, Location l) { return vj::parser::ast_interpolated_str_impl(a, p, n, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTExpr* ast_interpolated_str(Arena* a, ASTInterpPart* p, size_t n, vj::parser::ParserTokenLocation l) { return vj::parser::ast_interpolated_str_impl(a, p, n, l); }
ASTExpr* ast_bool_lit(Arena* a, bool v, Location l) { return vj::parser::ast_bool_lit_impl(a, v, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTExpr* ast_bool_lit(Arena* a, bool v, vj::parser::ParserTokenLocation l) { return vj::parser::ast_bool_lit_impl(a, v, l); }
ASTExpr* ast_null_lit(Arena* a, Location l) { return vj::parser::ast_null_lit_impl(a, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTExpr* ast_null_lit(Arena* a, vj::parser::ParserTokenLocation l) { return vj::parser::ast_null_lit_impl(a, l); }
ASTExpr* ast_identifier(Arena* a, const char* n, size_t z, Location l) { return vj::parser::ast_identifier_impl(a, n, z, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTExpr* ast_identifier(Arena* a, const char* n, size_t z, vj::parser::ParserTokenLocation l) { return vj::parser::ast_identifier_impl(a, n, z, l); }
ASTExpr* ast_binary_expr(Arena* a, ASTExpr* x, VJTokenType o, ASTExpr* y, Location l) { return vj::parser::ast_binary_expr_impl(a, x, ast_token_kind(o), y, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTExpr* ast_binary_expr(Arena* a, ASTExpr* x, ASTTokenKind o, ASTExpr* y, Location l) { return vj::parser::ast_binary_expr_impl(a, x, o, y, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTExpr* ast_binary_expr(Arena* a, ASTExpr* x, ASTTokenKind o, ASTExpr* y,
                         vj::parser::ParserTokenLocation l) { return vj::parser::ast_binary_expr_impl(a, x, o, y, l); }
ASTExpr* ast_unary_expr(Arena* a, VJTokenType o, ASTExpr* x, bool p, Location l) { return vj::parser::ast_unary_expr_impl(a, ast_token_kind(o), x, p, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTExpr* ast_unary_expr(Arena* a, ASTTokenKind o, ASTExpr* x, bool p, Location l) { return vj::parser::ast_unary_expr_impl(a, o, x, p, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTExpr* ast_unary_expr(Arena* a, ASTTokenKind o, ASTExpr* x, bool p,
                        vj::parser::ParserTokenLocation l) { return vj::parser::ast_unary_expr_impl(a, o, x, p, l); }
ASTExpr* ast_ternary_expr(Arena* a, ASTExpr* c, ASTExpr* t, ASTExpr* e, Location l) { return vj::parser::ast_ternary_expr_impl(a, c, t, e, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTExpr* ast_ternary_expr(Arena* a, ASTExpr* c, ASTExpr* t, ASTExpr* e, vj::parser::ParserTokenLocation l) { return vj::parser::ast_ternary_expr_impl(a, c, t, e, l); }
ASTExpr* ast_grouping_expr(Arena* a, ASTExpr* x, Location l) { return vj::parser::ast_grouping_expr_impl(a, x, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTExpr* ast_grouping_expr(Arena* a, ASTExpr* x, vj::parser::ParserTokenLocation l) { return vj::parser::ast_grouping_expr_impl(a, x, l); }
ASTExpr* ast_call_expr(Arena* a, ASTExpr* c, ASTExpr** x, size_t n, Location l) { return vj::parser::ast_call_expr_impl(a, c, x, n, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTExpr* ast_call_expr(Arena* a, ASTExpr* c, ASTExpr** x, size_t n, vj::parser::ParserTokenLocation l) { return vj::parser::ast_call_expr_impl(a, c, x, n, l); }
ASTExpr* ast_call_expr_with_type_args(Arena* a, ASTExpr* c, ASTTypeExpr** t, size_t tn, ASTExpr** x, size_t n, Location l) { return vj::parser::ast_call_expr_with_type_args_impl(a, c, t, tn, x, n, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTExpr* ast_call_expr_with_type_args(Arena* a, ASTExpr* c, ASTTypeExpr** t, size_t tn, ASTExpr** x, size_t n, vj::parser::ParserTokenLocation l) { return vj::parser::ast_call_expr_with_type_args_impl(a, c, t, tn, x, n, l); }
ASTExpr* ast_index_expr(Arena* a, ASTExpr* x, ASTExpr* i, Location l) { return vj::parser::ast_index_expr_impl(a, x, i, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTExpr* ast_index_expr(Arena* a, ASTExpr* x, ASTExpr* i, vj::parser::ParserTokenLocation l) { return vj::parser::ast_index_expr_impl(a, x, i, l); }
ASTExpr* ast_member_expr(Arena* a, ASTExpr* o, const char* m, size_t n, Location l) { return vj::parser::ast_member_expr_impl(a, o, m, n, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTExpr* ast_member_expr(Arena* a, ASTExpr* o, const char* m, size_t n, vj::parser::ParserTokenLocation l) { return vj::parser::ast_member_expr_impl(a, o, m, n, l); }
ASTExpr* ast_scope_expr(Arena* a, ASTExpr* o, const char* n, size_t z, Location l) { return vj::parser::ast_scope_expr_impl(a, o, n, z, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTExpr* ast_scope_expr(Arena* a, ASTExpr* o, const char* n, size_t z, vj::parser::ParserTokenLocation l) { return vj::parser::ast_scope_expr_impl(a, o, n, z, l); }
ASTExpr* ast_array_lit(Arena* a, ASTExpr** x, size_t n, Location l) { return vj::parser::ast_array_lit_impl(a, x, n, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTExpr* ast_array_lit(Arena* a, ASTExpr** x, size_t n, vj::parser::ParserTokenLocation l) { return vj::parser::ast_array_lit_impl(a, x, n, l); }
ASTExpr* ast_tuple_lit(Arena* a, ASTExpr** x, size_t n, Location l) { return vj::parser::ast_tuple_lit_impl(a, x, n, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTExpr* ast_tuple_lit(Arena* a, ASTExpr** x, size_t n, vj::parser::ParserTokenLocation l) { return vj::parser::ast_tuple_lit_impl(a, x, n, l); }
ASTExpr* ast_struct_lit(Arena* a, const char* n, size_t z, ASTStructField* f, size_t fn, Location l) { return vj::parser::ast_struct_lit_impl(a, n, z, f, fn, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTExpr* ast_struct_lit(Arena* a, const char* n, size_t z, ASTStructField* f, size_t fn, vj::parser::ParserTokenLocation l) { return vj::parser::ast_struct_lit_impl(a, n, z, f, fn, l); }
ASTExpr* ast_object_lit(Arena* a, ASTStructField* f, size_t n, Location l) { return vj::parser::ast_object_lit_impl(a, f, n, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTExpr* ast_object_lit(Arena* a, ASTStructField* f, size_t n, vj::parser::ParserTokenLocation l) { return vj::parser::ast_object_lit_impl(a, f, n, l); }
ASTExpr* ast_assign_expr(Arena* a, ASTExpr* t, VJTokenType o, ASTExpr* v, Location l) { return vj::parser::ast_assign_expr_impl(a, t, ast_token_kind(o), v, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTExpr* ast_assign_expr(Arena* a, ASTExpr* t, ASTTokenKind o, ASTExpr* v, Location l) { return vj::parser::ast_assign_expr_impl(a, t, o, v, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTExpr* ast_assign_expr(Arena* a, ASTExpr* t, ASTTokenKind o, ASTExpr* v,
                         vj::parser::ParserTokenLocation l) { return vj::parser::ast_assign_expr_impl(a, t, o, v, l); }
ASTExpr* ast_destruct_assign_expr(Arena* a, ASTPattern* p, ASTExpr* v, Location l) { return vj::parser::ast_destruct_assign_expr_impl(a, p, v, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTExpr* ast_destruct_assign_expr(Arena* a, ASTPattern* p, ASTExpr* v, vj::parser::ParserTokenLocation l) { return vj::parser::ast_destruct_assign_expr_impl(a, p, v, l); }
ASTExpr* ast_lambda_expr(Arena* a, ASTParam* p, size_t n, ASTExpr* e, ASTStmt* b, Location l) { return vj::parser::ast_lambda_expr_impl(a, p, n, e, b, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTExpr* ast_lambda_expr(Arena* a, ASTParam* p, size_t n, ASTExpr* e, ASTStmt* b, vj::parser::ParserTokenLocation l) { return vj::parser::ast_lambda_expr_impl(a, p, n, e, b, l); }
ASTExpr* ast_comptime_expr(Arena* a, ASTExpr* e, ASTStmt* b, bool ib, Location l) { return vj::parser::ast_comptime_expr_impl(a, e, b, ib, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTExpr* ast_comptime_expr(Arena* a, ASTExpr* e, ASTStmt* b, bool ib, vj::parser::ParserTokenLocation l) { return vj::parser::ast_comptime_expr_impl(a, e, b, ib, l); }
ASTExpr* ast_macro_call_expr(Arena* a, const char* n, size_t z, ASTExpr** x, size_t k, Location l) { return vj::parser::ast_macro_call_expr_impl(a, n, z, x, k, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTExpr* ast_macro_call_expr(Arena* a, const char* n, size_t z, ASTExpr** x, size_t k, vj::parser::ParserTokenLocation l) { return vj::parser::ast_macro_call_expr_impl(a, n, z, x, k, l); }
ASTExpr* ast_match_expr(Arena* a, ASTExpr* s, ASTMatchArm* x, size_t n, Location l) { return vj::parser::ast_match_expr_impl(a, s, x, n, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTExpr* ast_match_expr(Arena* a, ASTExpr* s, ASTMatchArm* x, size_t n, vj::parser::ParserTokenLocation l) { return vj::parser::ast_match_expr_impl(a, s, x, n, l); }
ASTExpr* ast_cast_expr(Arena* a, ASTExpr* x, ASTTypeExpr* t, Location l) { return vj::parser::ast_cast_expr_impl(a, x, t, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTExpr* ast_cast_expr(Arena* a, ASTExpr* x, ASTTypeExpr* t, vj::parser::ParserTokenLocation l) { return vj::parser::ast_cast_expr_impl(a, x, t, l); }

#include "vj/ast.hpp"
#include "vj/parser/ast_decl_generic_impl.hpp"
#include "vj/parser/token_view.hpp"

ASTDecl* ast_func_decl_generic(Arena* a, const char* n, size_t z, ASTTypeParam* t, size_t tz, ASTParam* p, size_t pn, ASTStmt* b, ASTTypeExpr* r, bool v, Location l) { return vj::parser::ast_func_decl_generic_impl(a, n, z, t, tz, p, pn, b, r, v, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTDecl* ast_struct_decl(Arena* a, const char* n, size_t z, ASTTypeParam* t, size_t tz, ASTStructFieldDecl* f, size_t fn, ASTDecl** m, size_t mn, ASTPropertyAccessor* x, size_t xn, Location l) { return vj::parser::ast_struct_decl_impl(a, n, z, t, tz, f, fn, m, mn, x, xn, vj::parser::ParserTokenLocation::from_legacy(l)); }

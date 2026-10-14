#include "vj/ast.hpp"
#include "vj/parser/ast_decl_types_impl.hpp"
#include "vj/parser/token_view.hpp"

ASTDecl* ast_macro_decl(Arena* a, const char* n, size_t z, ASTParam* p, size_t pn, ASTStmt* b, Location l) { return vj::parser::ast_macro_decl_impl(a, n, z, p, pn, b, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTDecl* ast_enum_decl(Arena* a, const char* n, size_t z, ASTTypeParam* p, size_t pn, ASTEnumVariant* v, size_t vn, Location l) { return vj::parser::ast_enum_decl_impl(a, n, z, p, pn, v, vn, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTDecl* ast_impl_decl(Arena* a, const char* n, size_t z, ASTTypeParam* p, size_t pn, ASTTypeExpr* t, const char* i, size_t iz, ASTTypeExpr* it, ASTDecl** m, size_t mn, Location l) { return vj::parser::ast_impl_decl_impl(a, n, z, p, pn, t, i, iz, it, m, mn, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTDecl* ast_interface_decl(Arena* a, const char* n, size_t z, ASTTypeParam* p, size_t pn, ASTTypeExpr** b, size_t bn, ASTInterfaceMethod* m, size_t mn, ASTInterfaceField* f, size_t fn, Location l) { return vj::parser::ast_interface_decl_impl(a, n, z, p, pn, b, bn, m, mn, f, fn, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTDecl* ast_type_alias_decl(Arena* a, const char* n, size_t z, ASTTypeParam* p, size_t pn, ASTTypeExpr* t, Location l) { return vj::parser::ast_type_alias_decl_impl(a, n, z, p, pn, t, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTDecl* ast_module_decl(Arena* a, const char* n, size_t z, ASTDecl** d, size_t dn, Location l) { return vj::parser::ast_module_decl_impl(a, n, z, d, dn, vj::parser::ParserTokenLocation::from_legacy(l)); }

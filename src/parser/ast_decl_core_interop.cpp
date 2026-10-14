#include "vj/ast.hpp"
#include "vj/parser/ast_decl_core_impl.hpp"
#include "vj/parser/token_view.hpp"

ASTDecl* ast_var_decl(Arena* a, const char* n, size_t z, ASTExpr* i, bool m, Location l) { return vj::parser::ast_var_decl_impl(a, n, z, i, m, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTDecl* ast_var_decl(Arena* a, const char* n, size_t z, ASTExpr* i, bool m,
                      vj::parser::ParserTokenLocation l) { return vj::parser::ast_var_decl_impl(a, n, z, i, m, l); }
void ast_decl_set_binding_kind(ASTDecl* d, ASTBindingKind k) { vj::parser::ast_decl_set_binding_kind_impl(d, k); }
ASTDecl* ast_func_decl(Arena* a, const char* n, size_t z, ASTParam* p, size_t pn, ASTStmt* b, const char* r, size_t rz, bool v, bool o, VJTokenType t, const char* q, size_t qz, Location l) { return vj::parser::ast_func_decl_impl(a, n, z, p, pn, b, r, rz, v, o, ast_token_kind(t), q, qz, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTDecl* ast_func_decl(Arena* a, const char* n, size_t z, ASTParam* p, size_t pn, ASTStmt* b, const char* r, size_t rz, bool v, bool o, ASTTokenKind t, const char* q, size_t qz, Location l) { return vj::parser::ast_func_decl_impl(a, n, z, p, pn, b, r, rz, v, o, t, q, qz, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTDecl* ast_func_decl(Arena* a, const char* n, size_t z, ASTParam* p, size_t pn, ASTStmt* b, const char* r, size_t rz, bool v, bool o, ASTTokenKind t, const char* q, size_t qz, vj::parser::ParserTokenLocation l) { return vj::parser::ast_func_decl_impl(a, n, z, p, pn, b, r, rz, v, o, t, q, qz, l); }
ASTDecl* ast_destruct_decl(Arena* a, ASTPattern* p, ASTExpr* i, bool m, Location l) { return vj::parser::ast_destruct_decl_impl(a, p, i, m, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTDecl* ast_destruct_decl(Arena* a, ASTPattern* p, ASTExpr* i, bool m, vj::parser::ParserTokenLocation l) { return vj::parser::ast_destruct_decl_impl(a, p, i, m, l); }
bool ast_pattern_allowed_in_context(const ASTPattern* p, ASTPatternContext c, const ASTPattern** i) { return vj::parser::ast_pattern_allowed_in_context_impl(p, c, i); }
bool ast_pattern_has_duplicate_bindings(const ASTPattern* p, const ASTPattern** d) { return vj::parser::ast_pattern_has_duplicate_bindings_impl(p, d); }

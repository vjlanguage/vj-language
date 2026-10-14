#include "vj/ast.hpp"
#include "vj/parser/ast_stmt_impl.hpp"
#include "vj/parser/token_view.hpp"

ASTStmt* ast_expr_stmt(Arena* a, ASTExpr* e, Location l) { return vj::parser::ast_expr_stmt_impl(a, e, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTStmt* ast_block_stmt(Arena* a, ASTStmt** s, size_t n, Location l) { return vj::parser::ast_block_stmt_impl(a, s, n, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTStmt* ast_if_stmt(Arena* a, ASTExpr* c, ASTStmt* t, ASTStmt* e, Location l) { return vj::parser::ast_if_stmt_impl(a, c, t, e, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTStmt* ast_while_stmt(Arena* a, ASTExpr* c, ASTStmt* b, Location l) { return vj::parser::ast_while_stmt_impl(a, c, b, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTStmt* ast_for_stmt(Arena* a, ASTStmt* i, ASTExpr* c, ASTExpr* x, ASTStmt* b, Location l) { return vj::parser::ast_for_stmt_impl(a, i, c, x, b, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTStmt* ast_for_in_stmt(Arena* a, const char* v, size_t z, ASTExpr* i, ASTExpr* r, bool q, ASTStmt* b, Location l) { return vj::parser::ast_for_in_stmt_impl(a, v, z, i, r, q, b, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTStmt* ast_for_in_stmt_pattern(Arena* a, ASTPattern* p, ASTExpr* i, ASTExpr* r, bool q, ASTStmt* b, Location l) { return vj::parser::ast_for_in_stmt_pattern_impl(a, p, i, r, q, b, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTStmt* ast_return_stmt(Arena* a, ASTExpr* v, Location l) { return vj::parser::ast_return_stmt_impl(a, v, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTStmt* ast_throw_stmt(Arena* a, ASTExpr* v, Location l) { return vj::parser::ast_throw_stmt_impl(a, v, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTStmt* ast_defer_stmt(Arena* a, ASTStmt* b, Location l) { return vj::parser::ast_defer_stmt_impl(a, b, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTStmt* ast_break_stmt(Arena* a, Location l) { return vj::parser::ast_break_stmt_impl(a, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTStmt* ast_continue_stmt(Arena* a, Location l) { return vj::parser::ast_continue_stmt_impl(a, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTStmt* ast_empty_stmt(Arena* a, Location l) { return vj::parser::ast_empty_stmt_impl(a, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTStmt* ast_comptime_stmt(Arena* a, ASTStmt* b, Location l) { return vj::parser::ast_comptime_stmt_impl(a, b, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTStmt* ast_decl_stmt(Arena* a, ASTDecl* d, Location l) { return vj::parser::ast_decl_stmt_impl(a, d, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTStmt* ast_try_catch_stmt(Arena* a, ASTStmt* t, ASTCatchClause* c, size_t n, ASTStmt* f, Location l) { return vj::parser::ast_try_catch_stmt_impl(a, t, c, n, f, vj::parser::ParserTokenLocation::from_legacy(l)); }

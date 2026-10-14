#pragma once

#include "vj/ast.hpp"
#include "vj/parser/token_view.hpp"

namespace vj::parser {

ASTStmt* ast_expr_stmt_impl(Arena* arena, ASTExpr* expr, ParserTokenLocation loc);
ASTStmt* ast_block_stmt_impl(Arena* arena, ASTStmt** stmts, size_t count, ParserTokenLocation loc);
ASTStmt* ast_if_stmt_impl(Arena* arena, ASTExpr* cond, ASTStmt* then_br, ASTStmt* else_br, ParserTokenLocation loc);
ASTStmt* ast_while_stmt_impl(Arena* arena, ASTExpr* cond, ASTStmt* body, ParserTokenLocation loc);
ASTStmt* ast_for_stmt_impl(Arena* arena, ASTStmt* init, ASTExpr* cond, ASTExpr* inc, ASTStmt* body, ParserTokenLocation loc);
ASTStmt* ast_for_in_stmt_impl(Arena* arena, const char* var, size_t var_len, ASTExpr* iterable, ASTExpr* range_end, bool range_inclusive, ASTStmt* body, ParserTokenLocation loc);
ASTStmt* ast_for_in_stmt_pattern_impl(Arena* arena, ASTPattern* pattern, ASTExpr* iterable, ASTExpr* range_end, bool range_inclusive, ASTStmt* body, ParserTokenLocation loc);
ASTStmt* ast_return_stmt_impl(Arena* arena, ASTExpr* value, ParserTokenLocation loc);
ASTStmt* ast_throw_stmt_impl(Arena* arena, ASTExpr* value, ParserTokenLocation loc);
ASTStmt* ast_defer_stmt_impl(Arena* arena, ASTStmt* body, ParserTokenLocation loc);
ASTStmt* ast_break_stmt_impl(Arena* arena, ParserTokenLocation loc);
ASTStmt* ast_continue_stmt_impl(Arena* arena, ParserTokenLocation loc);
ASTStmt* ast_empty_stmt_impl(Arena* arena, ParserTokenLocation loc);
ASTStmt* ast_comptime_stmt_impl(Arena* arena, ASTStmt* body, ParserTokenLocation loc);
ASTStmt* ast_decl_stmt_impl(Arena* arena, ASTDecl* decl, ParserTokenLocation loc);
ASTStmt* ast_try_catch_stmt_impl(Arena* arena, ASTStmt* try_body, ASTCatchClause* catch_clauses, size_t catch_count, ASTStmt* finally_body, ParserTokenLocation loc);

}  // namespace vj::parser

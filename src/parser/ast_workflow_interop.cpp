#include "vj/ast.hpp"
#include "vj/parser/ast_workflow_impl.hpp"
#include "vj/parser/token_view.hpp"

ASTStmt* ast_workflow_control_stmt(Arena* a, ASTWorkflowControlKind k, ASTStmt* b, Location l) { return vj::parser::ast_workflow_control_stmt_impl(a, k, b, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTStmt* ast_workflow_retry_stmt(Arena* a, uint64_t n, ASTStmt* b, Location l) { return vj::parser::ast_workflow_retry_stmt_impl(a, n, b, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTStmt* ast_workflow_timeout_stmt(Arena* a, uint64_t n, ASTStmt* b, ASTStmt* h, Location l) { return vj::parser::ast_workflow_timeout_stmt_impl(a, n, b, h, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTStmt* ast_workflow_compensate_stmt(Arena* a, ASTStmt* b, Location l) { return vj::parser::ast_workflow_compensate_stmt_impl(a, b, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTStmt* ast_workflow_wait_stmt(Arena* a, ASTExpr* t, Location l) { return vj::parser::ast_workflow_wait_stmt_impl(a, t, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTStmt* ast_workflow_delay_stmt(Arena* a, uint64_t n, Location l) { return vj::parser::ast_workflow_delay_stmt_impl(a, n, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTStmt* ast_workflow_timer_stmt(Arena* a, uint64_t n, Location l) { return vj::parser::ast_workflow_timer_stmt_impl(a, n, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTStmt* ast_workflow_await_event_stmt(Arena* a, ASTExpr* s, uint64_t n, Location l) { return vj::parser::ast_workflow_await_event_stmt_impl(a, s, n, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTStmt* ast_workflow_cancel_stmt(Arena* a, ASTExpr* t, Location l) { return vj::parser::ast_workflow_cancel_stmt_impl(a, t, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTStmt* ast_workflow_choose_stmt(Arena* a, ASTWorkflowChoiceArm* x, size_t n, Location l) { return vj::parser::ast_workflow_choose_stmt_impl(a, x, n, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTStmt* ast_workflow_for_each_stmt(Arena* a, const char* n, size_t z, ASTExpr* c, uint64_t m, bool p, ASTStmt* b, Location l) { return vj::parser::ast_workflow_for_each_stmt_impl(a, n, z, c, m, p, b, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTStmt* ast_workflow_map_stmt(Arena* a, const char* n, size_t z, ASTExpr* c, const char* r, size_t rz, uint64_t m, ASTStmt* b, Location l) { return vj::parser::ast_workflow_map_stmt_impl(a, n, z, c, r, rz, m, b, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTStmt* ast_workflow_reduce_stmt(Arena* a, ASTExpr* c, const char* r, size_t rz, const char* n, size_t nz, Location l) { return vj::parser::ast_workflow_reduce_stmt_impl(a, c, r, rz, n, nz, vj::parser::ParserTokenLocation::from_legacy(l)); }
ASTStmt* ast_workflow_join_stmt(Arena* a, ASTWorkflowJoinMode m, ASTStmt* b, Location l) { return vj::parser::ast_workflow_join_stmt_impl(a, m, b, vj::parser::ParserTokenLocation::from_legacy(l)); }

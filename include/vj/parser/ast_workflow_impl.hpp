#pragma once

#include "vj/ast.hpp"
#include "vj/parser/token_view.hpp"

namespace vj::parser {

ASTStmt* ast_workflow_control_stmt_impl(Arena* arena, ASTWorkflowControlKind kind, ASTStmt* body, ParserTokenLocation loc);
ASTStmt* ast_workflow_retry_stmt_impl(Arena* arena, uint64_t max_attempts, ASTStmt* body, ParserTokenLocation loc);
ASTStmt* ast_workflow_timeout_stmt_impl(Arena* arena, uint64_t timeout_ms, ASTStmt* body, ASTStmt* handler, ParserTokenLocation loc);
ASTStmt* ast_workflow_compensate_stmt_impl(Arena* arena, ASTStmt* body, ParserTokenLocation loc);
ASTStmt* ast_workflow_wait_stmt_impl(Arena* arena, ASTExpr* target, ParserTokenLocation loc);
ASTStmt* ast_workflow_delay_stmt_impl(Arena* arena, uint64_t duration_ms, ParserTokenLocation loc);
ASTStmt* ast_workflow_timer_stmt_impl(Arena* arena, uint64_t duration_ms, ParserTokenLocation loc);
ASTStmt* ast_workflow_await_event_stmt_impl(Arena* arena, ASTExpr* selector, uint64_t timeout_ms, ParserTokenLocation loc);
ASTStmt* ast_workflow_cancel_stmt_impl(Arena* arena, ASTExpr* target, ParserTokenLocation loc);
ASTStmt* ast_workflow_choose_stmt_impl(Arena* arena, ASTWorkflowChoiceArm* arms, size_t arm_count, ParserTokenLocation loc);
ASTStmt* ast_workflow_for_each_stmt_impl(Arena* arena, const char* item_name, size_t item_name_length, ASTExpr* collection, uint64_t max_concurrency, bool parallel_for, ASTStmt* body, ParserTokenLocation loc);
ASTStmt* ast_workflow_map_stmt_impl(Arena* arena, const char* item_name, size_t item_name_length, ASTExpr* collection, const char* result_name, size_t result_name_length, uint64_t max_concurrency, ASTStmt* body, ParserTokenLocation loc);
ASTStmt* ast_workflow_reduce_stmt_impl(Arena* arena, ASTExpr* collection, const char* reducer_name, size_t reducer_name_length, const char* result_name, size_t result_name_length, ParserTokenLocation loc);
ASTStmt* ast_workflow_join_stmt_impl(Arena* arena, ASTWorkflowJoinMode mode, ASTStmt* body, ParserTokenLocation loc);

}  // namespace vj::parser

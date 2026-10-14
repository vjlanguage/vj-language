#include "vj/arena.hpp"
#include "vj/ast.hpp"
using enum ASTStmtType;
#include "vj/ast.hpp"
#include "vj/parser/ast_stmt_impl.hpp"

using enum ASTWorkflowControlKind;

#include <cstring>

template <typename T>
static T* ast_stmt_alloc_node(Arena* arena) {
    T* node = static_cast<T*>(arena_alloc(arena, sizeof(T)));
    if (node) memset(node, 0, sizeof(T));
    return node;
}

namespace vj::parser {

#define ALLOC_NODE(arena, type) ast_stmt_alloc_node<type>(arena)

ASTStmt* ast_expr_stmt_impl(Arena* arena, ASTExpr* expr, ParserTokenLocation loc) {
    ASTStmt* stmt = ALLOC_NODE(arena, ASTStmt);
    if (!stmt) return nullptr;
    stmt->type = STMT_EXPRESSION;
    stmt->location = loc.to_legacy();
    stmt->as.expression.expr = expr;
    return stmt;
}

ASTStmt* ast_block_stmt_impl(Arena* arena, ASTStmt** stmts, size_t count, ParserTokenLocation loc) {
    ASTStmt* stmt = ALLOC_NODE(arena, ASTStmt);
    if (!stmt) return nullptr;
    stmt->type = STMT_BLOCK;
    stmt->location = loc.to_legacy();
    stmt->end_location = loc.to_legacy();
    stmt->as.block.statements = stmts;
    stmt->as.block.count = count;
    stmt->as.block.workflow_control = AST_WORKFLOW_CONTROL_NONE;
    stmt->as.block.workflow_join_mode = ASTWorkflowJoinMode::AST_WORKFLOW_JOIN_NONE;
    stmt->as.block.workflow_retry_max_attempts = 0;
    stmt->as.block.workflow_retry_backoff_ms = 0;
    stmt->as.block.workflow_retry_backoff_kind = 0;
    stmt->as.block.workflow_retry_predicate = nullptr;
    stmt->as.block.workflow_idempotency_key = nullptr;
    stmt->as.block.workflow_timeout_ms = 0;
    stmt->as.block.workflow_duration_ms = 0;
    stmt->as.block.workflow_event_selector = nullptr;
    stmt->as.block.workflow_timeout_handler = nullptr;
    stmt->as.block.workflow_compensation_handler = nullptr;
    stmt->as.block.workflow_choice_arms = nullptr;
    stmt->as.block.workflow_choice_arm_count = 0;
    stmt->as.block.workflow_item_name = nullptr;
    stmt->as.block.workflow_item_name_length = 0;
    stmt->as.block.workflow_collection = nullptr;
    stmt->as.block.workflow_max_concurrency = 0;
    stmt->as.block.workflow_parallel_for = false;
    stmt->as.block.workflow_result_name = nullptr;
    stmt->as.block.workflow_result_name_length = 0;
    stmt->as.block.workflow_reducer_name = nullptr;
    stmt->as.block.workflow_reducer_name_length = 0;
    stmt->as.block.end_line = 0;
    stmt->as.block.inner_comments = nullptr;
    stmt->as.block.inner_comment_count = 0;
    return stmt;
}

ASTStmt* ast_if_stmt_impl(Arena* arena, ASTExpr* cond, ASTStmt* then_br, ASTStmt* else_br, ParserTokenLocation loc) {
    ASTStmt* stmt = ALLOC_NODE(arena, ASTStmt);
    if (!stmt) return nullptr;
    stmt->type = STMT_IF;
    stmt->location = loc.to_legacy();
    stmt->as.if_stmt.condition = cond;
    stmt->as.if_stmt.then_branch = then_br;
    stmt->as.if_stmt.else_branch = else_br;
    stmt->as.if_stmt.binding_name = nullptr;
    stmt->as.if_stmt.binding_name_length = 0;
    stmt->as.if_stmt.binding_value = nullptr;
    stmt->as.if_stmt.checked_binding = nullptr;
    return stmt;
}
ASTStmt* ast_while_stmt_impl(Arena* arena, ASTExpr* cond, ASTStmt* body, ParserTokenLocation loc) {
    ASTStmt* stmt = ALLOC_NODE(arena, ASTStmt);
    if (!stmt) return nullptr;
    stmt->type = STMT_WHILE;
    stmt->location = loc.to_legacy();
    stmt->as.while_stmt.condition = cond;
    stmt->as.while_stmt.body = body;
    return stmt;
}
ASTStmt* ast_for_stmt_impl(Arena* arena, ASTStmt* init, ASTExpr* cond, ASTExpr* inc, ASTStmt* body, ParserTokenLocation loc) {
    ASTStmt* stmt = ALLOC_NODE(arena, ASTStmt);
    if (!stmt) return nullptr;
    stmt->type = STMT_FOR;
    stmt->location = loc.to_legacy();
    stmt->as.for_stmt.init = init;
    stmt->as.for_stmt.condition = cond;
    stmt->as.for_stmt.increment = inc;
    stmt->as.for_stmt.body = body;
    return stmt;
}
ASTStmt* ast_for_in_stmt_impl(Arena* arena, const char* var, size_t var_len, ASTExpr* iterable, ASTExpr* range_end, bool range_inclusive, ASTStmt* body, ParserTokenLocation loc) {
    ASTStmt* stmt = ALLOC_NODE(arena, ASTStmt);
    if (!stmt) return nullptr;
    stmt->type = STMT_FOR_IN;
    stmt->location = loc.to_legacy();
    stmt->as.for_in.pattern = ast_pattern_identifier(arena, var, var_len, false, loc.to_legacy());
    if (!stmt->as.for_in.pattern) return nullptr;
    stmt->as.for_in.iterable = iterable;
    stmt->as.for_in.range_end = range_end;
    stmt->as.for_in.range_inclusive = range_inclusive;
    stmt->as.for_in.body = body;
    return stmt;
}
ASTStmt* ast_for_in_stmt_pattern_impl(Arena* arena, ASTPattern* pattern, ASTExpr* iterable, ASTExpr* range_end, bool range_inclusive, ASTStmt* body, ParserTokenLocation loc) {
    ASTStmt* stmt = ALLOC_NODE(arena, ASTStmt);
    if (!stmt) return nullptr;
    stmt->type = STMT_FOR_IN;
    stmt->location = loc.to_legacy();
    stmt->as.for_in.pattern = pattern;
    stmt->as.for_in.iterable = iterable;
    stmt->as.for_in.range_end = range_end;
    stmt->as.for_in.range_inclusive = range_inclusive;
    stmt->as.for_in.body = body;
    return stmt;
}
ASTStmt* ast_return_stmt_impl(Arena* arena, ASTExpr* value, ParserTokenLocation loc) {
    ASTStmt* stmt = ALLOC_NODE(arena, ASTStmt);
    if (!stmt) return nullptr;
    stmt->type = STMT_RETURN;
    stmt->location = loc.to_legacy();
    stmt->as.return_stmt.value = value;
    stmt->as.return_stmt.is_workflow_output = false;
    stmt->as.return_stmt.workflow_output_name = nullptr;
    stmt->as.return_stmt.workflow_output_name_length = 0;
    stmt->as.return_stmt.is_workflow_publish = false;
    stmt->as.return_stmt.workflow_publish_name = nullptr;
    stmt->as.return_stmt.workflow_publish_name_length = 0;
    stmt->as.return_stmt.is_workflow_artifact = false;
    stmt->as.return_stmt.workflow_artifact_name = nullptr;
    stmt->as.return_stmt.workflow_artifact_name_length = 0;
    return stmt;
}
ASTStmt* ast_throw_stmt_impl(Arena* arena, ASTExpr* value, ParserTokenLocation loc) {
    ASTStmt* stmt = ALLOC_NODE(arena, ASTStmt);
    if (!stmt) return nullptr;
    stmt->type = STMT_THROW;
    stmt->location = loc.to_legacy();
    stmt->as.throw_stmt.value = value;
    return stmt;
}
ASTStmt* ast_defer_stmt_impl(Arena* arena, ASTStmt* body, ParserTokenLocation loc) {
    ASTStmt* stmt = ALLOC_NODE(arena, ASTStmt);
    if (!stmt) return nullptr;
    stmt->type = STMT_DEFER;
    stmt->location = loc.to_legacy();
    stmt->as.defer_stmt.stmt = body;
    return stmt;
}
ASTStmt* ast_break_stmt_impl(Arena* arena, ParserTokenLocation loc) {
    ASTStmt* stmt = ALLOC_NODE(arena, ASTStmt);
    if (!stmt) return nullptr;
    stmt->type = STMT_BREAK;
    stmt->location = loc.to_legacy();
    return stmt;
}
ASTStmt* ast_continue_stmt_impl(Arena* arena, ParserTokenLocation loc) {
    ASTStmt* stmt = ALLOC_NODE(arena, ASTStmt);
    if (!stmt) return nullptr;
    stmt->type = STMT_CONTINUE;
    stmt->location = loc.to_legacy();
    return stmt;
}
ASTStmt* ast_empty_stmt_impl(Arena* arena, ParserTokenLocation loc) {
    ASTStmt* stmt = ALLOC_NODE(arena, ASTStmt);
    if (!stmt) return nullptr;
    stmt->type = STMT_EMPTY;
    stmt->location = loc.to_legacy();
    return stmt;
}
ASTStmt* ast_comptime_stmt_impl(Arena* arena, ASTStmt* body, ParserTokenLocation loc) {
    ASTStmt* stmt = ALLOC_NODE(arena, ASTStmt);
    if (!stmt) return nullptr;
    stmt->type = STMT_COMPTIME;
    stmt->location = loc.to_legacy();
    stmt->as.comptime.body = body;
    return stmt;
}
ASTStmt* ast_decl_stmt_impl(Arena* arena, ASTDecl* decl, ParserTokenLocation loc) {
    ASTStmt* stmt = ALLOC_NODE(arena, ASTStmt);
    if (!stmt) return nullptr;
    stmt->type = STMT_DECL;
    stmt->location = loc.to_legacy();
    stmt->as.decl_stmt.decl = decl;
    return stmt;
}
ASTStmt* ast_try_catch_stmt_impl(Arena* arena, ASTStmt* try_body, ASTCatchClause* catch_clauses, size_t catch_count, ASTStmt* finally_body, ParserTokenLocation loc) {
    ASTStmt* stmt = ALLOC_NODE(arena, ASTStmt);
    if (!stmt) return nullptr;
    stmt->type = STMT_TRY;
    stmt->location = loc.to_legacy();
    stmt->as.try_catch.try_body = try_body;
    stmt->as.try_catch.catch_clauses = catch_clauses;
    stmt->as.try_catch.catch_count = catch_count;
    stmt->as.try_catch.finally_body = finally_body;
    return stmt;
}

#undef ALLOC_NODE

}  // namespace vj::parser

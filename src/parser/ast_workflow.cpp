#include "vj/arena.hpp"
#include "vj/ast.hpp"
using enum ASTStmtType;
#include "vj/ast.hpp"
#include "vj/parser/ast_workflow_impl.hpp"

using enum ASTWorkflowControlKind;

#include <cstring>

template <typename T>
static T* ast_workflow_alloc_node(Arena* arena) {
    T* node = static_cast<T*>(arena_alloc(arena, sizeof(T)));
    if (node) memset(node, 0, sizeof(T));
    return node;
}

namespace vj::parser {

ASTStmt* ast_workflow_control_stmt_impl(Arena* arena, ASTWorkflowControlKind kind, ASTStmt* body, ParserTokenLocation loc) {
    if (!body || body->type != STMT_BLOCK || kind == AST_WORKFLOW_CONTROL_NONE) return nullptr;
    ASTStmt* stmt = ast_workflow_alloc_node<ASTStmt>(arena);
    if (!stmt) return nullptr;
    stmt->type = STMT_BLOCK;
    stmt->location = loc.to_legacy();
    stmt->end_location = body->end_location;
    stmt->as.block = body->as.block;
    stmt->as.block.workflow_control = kind;
    stmt->as.block.workflow_join_mode = ASTWorkflowJoinMode::AST_WORKFLOW_JOIN_NONE;
    stmt->as.block.workflow_retry_max_attempts = 0;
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
    return stmt;
}

ASTStmt* ast_workflow_retry_stmt_impl(Arena* arena, uint64_t max_attempts, ASTStmt* body, ParserTokenLocation loc) {
    if (max_attempts == 0 || !body || body->type != STMT_BLOCK) return nullptr;
    ASTStmt* stmt = ast_workflow_control_stmt_impl(arena, AST_WORKFLOW_CONTROL_RETRY, body, loc);
    if (stmt) stmt->as.block.workflow_retry_max_attempts = max_attempts;
    return stmt;
}
ASTStmt* ast_workflow_timeout_stmt_impl(Arena* arena, uint64_t timeout_ms, ASTStmt* body, ASTStmt* handler, ParserTokenLocation loc) {
    if (timeout_ms == 0 || !body || body->type != STMT_BLOCK || !handler || handler->type != STMT_BLOCK) return nullptr;
    ASTStmt* stmt = ast_workflow_control_stmt_impl(arena, AST_WORKFLOW_CONTROL_TIMEOUT, body, loc);
    if (stmt) {
        stmt->as.block.workflow_timeout_ms = timeout_ms;
        stmt->as.block.workflow_timeout_handler = handler;
    }
    return stmt;
}
ASTStmt* ast_workflow_compensate_stmt_impl(Arena* arena, ASTStmt* body, ParserTokenLocation loc) {
    if (!body || body->type != STMT_BLOCK || body->as.block.count == 0) return nullptr;
    ASTStmt* stmt = ast_workflow_control_stmt_impl(arena, AST_WORKFLOW_CONTROL_COMPENSATE, body, loc);
    if (stmt) stmt->as.block.workflow_compensation_handler = body;
    return stmt;
}
ASTStmt* ast_workflow_wait_stmt_impl(Arena* arena, ASTExpr* target, ParserTokenLocation loc) {
    if (!target) return nullptr;
    ASTStmt* stmt = ast_block_stmt(arena, nullptr, 0, loc.to_legacy());
    if (!stmt) return nullptr;
    stmt->as.block.workflow_control = AST_WORKFLOW_CONTROL_WAIT;
    stmt->as.block.workflow_collection = target;
    return stmt;
}
ASTStmt* ast_workflow_delay_stmt_impl(Arena* arena, uint64_t duration_ms, ParserTokenLocation loc) {
    if (duration_ms == 0) return nullptr;
    ASTStmt* stmt = ast_block_stmt(arena, nullptr, 0, loc.to_legacy());
    if (!stmt) return nullptr;
    stmt->as.block.workflow_control = AST_WORKFLOW_CONTROL_DELAY;
    stmt->as.block.workflow_duration_ms = duration_ms;
    return stmt;
}
ASTStmt* ast_workflow_timer_stmt_impl(Arena* arena, uint64_t duration_ms, ParserTokenLocation loc) {
    if (duration_ms == 0) return nullptr;
    ASTStmt* stmt = ast_block_stmt(arena, nullptr, 0, loc.to_legacy());
    if (!stmt) return nullptr;
    stmt->as.block.workflow_control = AST_WORKFLOW_CONTROL_TIMER;
    stmt->as.block.workflow_duration_ms = duration_ms;
    return stmt;
}
ASTStmt* ast_workflow_await_event_stmt_impl(Arena* arena, ASTExpr* selector, uint64_t timeout_ms, ParserTokenLocation loc) {
    if (!selector) return nullptr;
    ASTStmt* stmt = ast_block_stmt(arena, nullptr, 0, loc.to_legacy());
    if (!stmt) return nullptr;
    stmt->as.block.workflow_control = AST_WORKFLOW_CONTROL_AWAIT_EVENT;
    stmt->as.block.workflow_event_selector = selector;
    stmt->as.block.workflow_timeout_ms = timeout_ms;
    return stmt;
}
ASTStmt* ast_workflow_cancel_stmt_impl(Arena* arena, ASTExpr* target, ParserTokenLocation loc) {
    if (!target) return nullptr;
    ASTStmt* stmt = ast_block_stmt(arena, nullptr, 0, loc.to_legacy());
    if (!stmt) return nullptr;
    stmt->as.block.workflow_control = AST_WORKFLOW_CONTROL_CANCEL;
    stmt->as.block.workflow_collection = target;
    return stmt;
}
ASTStmt* ast_workflow_choose_stmt_impl(Arena* arena, ASTWorkflowChoiceArm* arms, size_t arm_count, ParserTokenLocation loc) {
    if (!arms || arm_count == 0) return nullptr;
    bool saw_else = false;
    for (size_t index = 0; index < arm_count; ++index) {
        const ASTWorkflowChoiceArm& arm = arms[index];
        if (!arm.body || arm.body->type != STMT_BLOCK ||
            (arm.is_else ? (arm.condition != nullptr || index + 1 != arm_count || saw_else)
                         : (arm.condition == nullptr || saw_else))) return nullptr;
        saw_else = saw_else || arm.is_else;
    }
    ASTStmt* body = ast_block_stmt(arena, nullptr, 0, loc.to_legacy());
    if (!body) return nullptr;
    body->as.block.workflow_control = AST_WORKFLOW_CONTROL_CHOOSE;
    body->as.block.workflow_choice_arms = arms;
    body->as.block.workflow_choice_arm_count = arm_count;
    return body;
}
ASTStmt* ast_workflow_for_each_stmt_impl(Arena* arena, const char* item_name, size_t item_name_length, ASTExpr* collection, uint64_t max_concurrency, bool parallel_for, ASTStmt* body, ParserTokenLocation loc) {
    if (!item_name || item_name_length == 0 || !collection || max_concurrency == 0 || !body || body->type != STMT_BLOCK) return nullptr;
    ASTStmt* stmt = ast_workflow_control_stmt_impl(arena, AST_WORKFLOW_CONTROL_FOR_EACH, body, loc);
    if (!stmt) return nullptr;
    stmt->as.block.workflow_item_name = item_name;
    stmt->as.block.workflow_item_name_length = item_name_length;
    stmt->as.block.workflow_collection = collection;
    stmt->as.block.workflow_max_concurrency = max_concurrency;
    stmt->as.block.workflow_parallel_for = parallel_for;
    return stmt;
}
ASTStmt* ast_workflow_map_stmt_impl(Arena* arena, const char* item_name, size_t item_name_length, ASTExpr* collection, const char* result_name, size_t result_name_length, uint64_t max_concurrency, ASTStmt* body, ParserTokenLocation loc) {
    if (!item_name || item_name_length == 0 || !collection || !result_name || result_name_length == 0 || !body || body->type != STMT_BLOCK) return nullptr;
    ASTStmt* stmt = ast_workflow_control_stmt_impl(arena, AST_WORKFLOW_CONTROL_MAP, body, loc);
    if (!stmt) return nullptr;
    stmt->as.block.workflow_item_name = item_name;
    stmt->as.block.workflow_item_name_length = item_name_length;
    stmt->as.block.workflow_collection = collection;
    stmt->as.block.workflow_result_name = result_name;
    stmt->as.block.workflow_result_name_length = result_name_length;
    stmt->as.block.workflow_max_concurrency = max_concurrency;
    return stmt;
}
ASTStmt* ast_workflow_reduce_stmt_impl(Arena* arena, ASTExpr* collection, const char* reducer_name, size_t reducer_name_length, const char* result_name, size_t result_name_length, ParserTokenLocation loc) {
    if (!collection || !reducer_name || reducer_name_length == 0 || !result_name || result_name_length == 0) return nullptr;
    ASTStmt* stmt = ast_block_stmt(arena, nullptr, 0, loc.to_legacy());
    if (!stmt) return nullptr;
    stmt->as.block.workflow_control = AST_WORKFLOW_CONTROL_REDUCE;
    stmt->as.block.workflow_collection = collection;
    stmt->as.block.workflow_reducer_name = reducer_name;
    stmt->as.block.workflow_reducer_name_length = reducer_name_length;
    stmt->as.block.workflow_result_name = result_name;
    stmt->as.block.workflow_result_name_length = result_name_length;
    return stmt;
}
ASTStmt* ast_workflow_join_stmt_impl(Arena* arena, ASTWorkflowJoinMode mode, ASTStmt* body, ParserTokenLocation loc) {
    if (!body || body->type != STMT_BLOCK || mode == ASTWorkflowJoinMode::AST_WORKFLOW_JOIN_NONE) return nullptr;
    ASTStmt* stmt = ast_workflow_control_stmt_impl(arena, AST_WORKFLOW_CONTROL_JOIN, body, loc);
    if (stmt) stmt->as.block.workflow_join_mode = mode;
    return stmt;
}

}  // namespace vj::parser

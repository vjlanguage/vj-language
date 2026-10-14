#ifndef VJ_SOURCE_TASK_CONTRACT_HPP
#define VJ_SOURCE_TASK_CONTRACT_HPP
#include "vj/ast.hpp"
#include <cstring>
inline bool vj_is_source_task_application(const ASTTypeExpr* expression) {
    if (!expression || expression->kind != ASTTypeExprKind::AST_TYPE_APPLIED) return false;
    const auto* base = expression->as.applied.base;
    return base && base->kind == ASTTypeExprKind::AST_TYPE_NAMED && base->as.named.name &&
           base->as.named.length == 4 && std::memcmp(base->as.named.name, "Task", 4) == 0;
}
#endif

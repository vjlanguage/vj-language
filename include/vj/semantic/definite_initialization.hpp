#ifndef VJ_SEMANTIC_DEFINITE_INITIALIZATION_HPP
#define VJ_SEMANTIC_DEFINITE_INITIALIZATION_HPP

#include "vj/ast_visitor.hpp"
#include "vj/symbol_table.hpp"
#include <algorithm>
#include <optional>
#include <unordered_set>
#include <vector>

namespace vj::semantic {

// Source-level must analysis, independent of executable reachability and layouts.
// Only explicitly uninitialized locals need facts; parameters, pattern bindings,
// globals and initialized declarations already have checked initialization owners.
class DefiniteInitialization final {
    using Facts = std::unordered_set<const Symbol*>;
    using Flow = std::optional<Facts>;
    struct Loop { Flow breaks; Flow continues; };
    Facts tracked_;
    Flow flow_{Facts{}};
    std::vector<Loop> loops_;
    const Symbol* invalid_ = nullptr;
    Location location_{};

    static Flow merge(Flow left, const Flow& right) {
        if (!left) return right;
        if (!right) return left;
        std::erase_if(*left, [&](const Symbol* symbol) { return !right->contains(symbol); });
        return left;
    }
    bool read(const Symbol* symbol, Location location) {
        if (flow_ && symbol && tracked_.contains(symbol) && !flow_->contains(symbol)) {
            invalid_ = symbol; location_ = location; return false;
        }
        return true;
    }
    void write(const Symbol* symbol) {
        if (flow_ && tracked_.contains(symbol)) flow_->insert(symbol);
    }
    bool expression(ASTExpr* node) {
        if (!node || !flow_) return true;
        ASTVisitor visitor{}; ast_visitor_init(&visitor);
        visitor.visit_expr = [&](ASTExpr* expr, void*) {
            using enum ASTExprType;
            using enum ASTVisitorResult;
            switch (expr->type) {
                case EXPR_IDENTIFIER:
                    return read(expr->as.identifier.checked_binding, expr->location) ? AST_VISIT_CONTINUE : AST_VISIT_STOP;
                case EXPR_ASSIGNMENT: {
                    const auto& assignment = expr->as.assign;
                    const auto* target = assignment.target;
                    if (!target) return AST_VISIT_CONTINUE;
                    const bool local = target->type == EXPR_IDENTIFIER;
                    if ((!local || assignment.op != ASTTokenKind::ASSIGN) &&
                        !expression(assignment.target)) return AST_VISIT_STOP;
                    if (!expression(assignment.value)) return AST_VISIT_STOP;
                    if (local) write(target->as.identifier.checked_binding);
                    return AST_VISIT_SKIP_CHILDREN;
                }
                case EXPR_DESTRUCT_ASSIGN: {
                    if (!expression(expr->as.destruct_assign.value)) return AST_VISIT_STOP;
                    ASTVisitor bindings{}; ast_visitor_init(&bindings);
                    bindings.visit_pattern = [&](ASTPattern* binding, void*) {
                        write(binding->checked_binding); return AST_VISIT_CONTINUE;
                    };
                    ast_visitor_visit_pattern(&bindings, expr->as.destruct_assign.pattern, nullptr);
                    return AST_VISIT_SKIP_CHILDREN;
                }
                case EXPR_BINARY: {
                    const auto& binary = expr->as.binary;
                    if (!expression(binary.left)) return AST_VISIT_STOP;
                    const auto before = flow_;
                    if (!expression(binary.right)) return AST_VISIT_STOP;
                    if (binary.op == ASTTokenKind::AND || binary.op == ASTTokenKind::OR ||
                        binary.op == ASTTokenKind::QUESTION_QUESTION) flow_ = merge(before, flow_);
                    return AST_VISIT_SKIP_CHILDREN;
                }
                case EXPR_TERNARY: {
                    if (!expression(expr->as.ternary.condition)) return AST_VISIT_STOP;
                    const auto before = flow_;
                    if (!expression(expr->as.ternary.then_expr)) return AST_VISIT_STOP;
                    const auto first = flow_; flow_ = before;
                    if (!expression(expr->as.ternary.else_expr)) return AST_VISIT_STOP;
                    flow_ = merge(first, flow_); return AST_VISIT_SKIP_CHILDREN;
                }
                case EXPR_MATCH: {
                    const auto& match = expr->as.match;
                    if (!expression(match.subject)) return AST_VISIT_STOP;
                    const auto before = flow_; Flow exits; bool exhaustive = false;
                    for (size_t i = 0; i < match.arm_count; ++i) {
                        flow_ = before;
                        if (!pattern(match.arms[i].pattern) || !expression(match.arms[i].value) ||
                            !statement(match.arms[i].body)) return AST_VISIT_STOP;
                        exits = merge(exits, flow_);
                        const auto* arm = match.arms[i].pattern;
                        if (arm && (arm->kind == ASTPatternKind::PATTERN_WILDCARD ||
                            arm->kind == ASTPatternKind::PATTERN_IDENTIFIER)) exhaustive = true;
                    }
                    flow_ = exhaustive ? exits : merge(before, exits); return AST_VISIT_SKIP_CHILDREN;
                }
                case EXPR_LAMBDA: {
                    const auto& lambda = expr->as.lambda;
                    for (size_t i = 0; i < lambda.capture_count; ++i)
                        if (!read(lambda.captures[i].checked_binding, expr->location)) return AST_VISIT_STOP;
                    return AST_VISIT_SKIP_CHILDREN;
                }
                default: return AST_VISIT_CONTINUE;
            }
        };
        visitor.visit_stmt = [&](ASTStmt* stmt, void*) {
            return statement(stmt) ? ASTVisitorResult::AST_VISIT_SKIP_CHILDREN : ASTVisitorResult::AST_VISIT_STOP;
        };
        return ast_visitor_visit_expr(&visitor, node, nullptr) != ASTVisitorResult::AST_VISIT_STOP;
    }
    bool pattern(ASTPattern* node) {
        if (!node) return true;
        ASTVisitor visitor{}; ast_visitor_init(&visitor);
        visitor.visit_expr = [&](ASTExpr* expr, void*) {
            return expression(expr) ? ASTVisitorResult::AST_VISIT_SKIP_CHILDREN : ASTVisitorResult::AST_VISIT_STOP;
        };
        return ast_visitor_visit_pattern(&visitor, node, nullptr) != ASTVisitorResult::AST_VISIT_STOP;
    }
    bool statement(ASTStmt* node) {
        if (!node || !flow_) return true;
        using enum ASTStmtType;
        switch (node->type) {
            case STMT_BLOCK:
                for (size_t i = 0; i < node->as.block.count; ++i)
                    if (!statement(node->as.block.statements[i])) return false;
                return true;
            case STMT_EXPRESSION: return expression(node->as.expression.expr);
            case STMT_DECL: {
                const auto* declaration = node->as.decl_stmt.decl;
                if (!declaration) return true;
                if (declaration->type == ASTDeclType::DECL_VARIABLE) {
                    const auto& var = declaration->as.var;
                    if (tracked_.contains(var.checked_binding)) flow_->erase(var.checked_binding);
                    if (!expression(var.initializer)) return false;
                    if (var.initializer) write(var.checked_binding);
                } else if (declaration->type == ASTDeclType::DECL_DESTRUCTURE)
                    return expression(declaration->as.destruct.initializer);
                return true;
            }
            case STMT_IF: {
                const auto& branch = node->as.if_stmt;
                if (!expression(branch.condition) || !expression(branch.binding_value)) return false;
                const auto before = flow_;
                if (!statement(branch.then_branch)) return false;
                const auto first = flow_; flow_ = before;
                if (!statement(branch.else_branch)) return false;
                flow_ = merge(first, flow_); return true;
            }
            case STMT_WHILE:
            case STMT_FOR:
            case STMT_FOR_IN: {
                ASTStmt* loop_body = nullptr; ASTExpr* increment = nullptr;
                if (node->type == STMT_WHILE) {
                    if (!expression(node->as.while_stmt.condition)) return false;
                    loop_body = node->as.while_stmt.body;
                } else if (node->type == STMT_FOR) {
                    if (!statement(node->as.for_stmt.init) || !expression(node->as.for_stmt.condition)) return false;
                    loop_body = node->as.for_stmt.body; increment = node->as.for_stmt.increment;
                } else {
                    if (!expression(node->as.for_in.iterable) || !expression(node->as.for_in.range_end) ||
                        !pattern(node->as.for_in.pattern)) return false;
                    loop_body = node->as.for_in.body;
                }
                const auto before = flow_; loops_.push_back({});
                if (!statement(loop_body)) return false;
                flow_ = merge(flow_, loops_.back().continues);
                if (!expression(increment)) return false;
                flow_ = merge(before, loops_.back().breaks); loops_.pop_back(); return true;
            }
            case STMT_BREAK:
                if (!loops_.empty()) loops_.back().breaks = merge(loops_.back().breaks, flow_);
                flow_.reset(); return true;
            case STMT_CONTINUE:
                if (!loops_.empty()) loops_.back().continues = merge(loops_.back().continues, flow_);
                flow_.reset(); return true;
            case STMT_RETURN:
            case STMT_THROW:
                if (!expression(node->type == STMT_RETURN ? node->as.return_stmt.value : node->as.throw_stmt.value)) return false;
                flow_.reset(); return true;
            case STMT_DEFER: {
                // Deferred captures must be initialized when registered; its writes
                // cannot initialize values used before scope exit.
                const auto before = flow_;
                if (!statement(node->as.defer_stmt.stmt)) return false;
                flow_ = before; return true;
            }
            case STMT_TRY: {
                const auto before = flow_;
                if (!statement(node->as.try_catch.try_body)) return false;
                auto exits = flow_;
                for (size_t i = 0; i < node->as.try_catch.catch_count; ++i) {
                    flow_ = before;
                    if (!statement(node->as.try_catch.catch_clauses[i].body)) return false;
                    exits = merge(exits, flow_);
                }
                // Finally also runs on exceptional and returning paths. Validate
                // against entry facts; only normal exits remain successors.
                if (node->as.try_catch.finally_body) {
                    flow_ = merge(exits, before);
                    if (!statement(node->as.try_catch.finally_body)) return false;
                    if (!exits) flow_.reset();
                } else flow_ = exits;
                return true;
            }
            case STMT_COMPTIME: return statement(node->as.comptime.body);
            case STMT_EMPTY: return true;
        }
        return true;
    }
public:
    bool body(ASTStmt* block, ASTExpr* expr = nullptr) {
        ASTVisitor collect{}; ast_visitor_init(&collect);
        collect.visit_expr = [](ASTExpr* node, void*) {
            return node->type == ASTExprType::EXPR_LAMBDA
                ? ASTVisitorResult::AST_VISIT_SKIP_CHILDREN : ASTVisitorResult::AST_VISIT_CONTINUE;
        };
        collect.visit_decl = [&](ASTDecl* node, void*) {
            if (node->type == ASTDeclType::DECL_FUNCTION) return ASTVisitorResult::AST_VISIT_SKIP_CHILDREN;
            if (node->type == ASTDeclType::DECL_VARIABLE && !node->as.var.initializer &&
                !node->as.var.is_workflow_input && node->as.var.checked_binding)
                tracked_.insert(node->as.var.checked_binding);
            return ASTVisitorResult::AST_VISIT_CONTINUE;
        };
        if (block) ast_visitor_visit_stmt(&collect, block, nullptr);
        if (expr) ast_visitor_visit_expr(&collect, expr, nullptr);
        // Lexical discovery validates nested callable bodies separately, even
        // in unreachable source. No uninitialized locals means no flow facts.
        if (tracked_.empty()) return true;
        return statement(block) && expression(expr);
    }
    const Symbol* invalid_binding() const { return invalid_; }
    Location invalid_location() const { return location_; }
};
}
#endif

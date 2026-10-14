#pragma once

#include "vj/ast_visitor.hpp"

namespace vj::parser {

void ast_visitor_init_impl(ASTVisitor* visitor);
void ast_visitor_reset_impl(ASTVisitor* visitor);
ASTVisitorResult ast_visitor_visit_program_impl(const ASTVisitor* visitor, ASTProgram* program,
                                               void* ctx);
ASTVisitorResult ast_visitor_visit_expr_impl(const ASTVisitor* visitor, ASTExpr* expr, void* ctx);
ASTVisitorResult ast_visitor_visit_type_impl(const ASTVisitor* visitor, ASTTypeExpr* type, void* ctx);
ASTVisitorResult ast_visitor_visit_pattern_impl(const ASTVisitor* visitor, ASTPattern* pattern,
                                               void* ctx);
ASTVisitorResult ast_visitor_visit_stmt_impl(const ASTVisitor* visitor, ASTStmt* stmt, void* ctx);
ASTVisitorResult ast_visitor_visit_decl_impl(const ASTVisitor* visitor, ASTDecl* decl, void* ctx);
void ast_visitor_make_counter_impl(ASTVisitor* visitor, size_t* count_ptr);
void ast_visitor_make_identifier_collector_impl(ASTVisitor* visitor, const char** names,
                                                size_t max_names, size_t* count_ptr);
void ast_visitor_collector_init_impl(ASTVisitorCollector* collector, void** buffer, size_t capacity);
bool ast_visitor_collector_add_impl(ASTVisitorCollector* collector, void* node);
ASTVisitorResult ast_visitor_visit_all_exprs_impl(const ASTVisitor* visitor, ASTProgram* program,
                                                 void* ctx);
ASTVisitorResult ast_visitor_visit_matching_impl(const ASTVisitor* visitor, ASTProgram* program,
                                                ASTNodePredicate predicate, void* predicate_ctx,
                                                void* visitor_ctx);
size_t ast_count_nodes(const ASTProgram* program);
size_t ast_count_exprs(const ASTProgram* program);
size_t ast_count_stmts(const ASTProgram* program);
size_t ast_count_decls(const ASTProgram* program);
size_t ast_max_depth(const ASTProgram* program);
bool ast_expr_contains_identifier(const ASTExpr* expr, const char* name);
size_t ast_find_calls(const ASTProgram* program, ASTExpr** calls, size_t max_calls);
size_t ast_find_var_decls(const ASTProgram* program, ASTDecl** decls, size_t max_decls);

}  // namespace vj::parser

#include "vj/ast_visitor.hpp"
using enum ASTVisitorResult;
#include "vj/parser/ast_visitor_impl.hpp"

void ast_visitor_init(ASTVisitor* visitor) { vj::parser::ast_visitor_init_impl(visitor); }
void ast_visitor_reset(ASTVisitor* visitor) { vj::parser::ast_visitor_reset_impl(visitor); }
ASTVisitorResult ast_visitor_visit_program(const ASTVisitor* visitor, ASTProgram* program, void* ctx) {
    return vj::parser::ast_visitor_visit_program_impl(visitor, program, ctx);
}
ASTVisitorResult ast_visitor_visit_expr(const ASTVisitor* visitor, ASTExpr* expr, void* ctx) {
    return vj::parser::ast_visitor_visit_expr_impl(visitor, expr, ctx);
}
ASTVisitorResult ast_visitor_visit_type(const ASTVisitor* visitor, ASTTypeExpr* type, void* ctx) {
    return vj::parser::ast_visitor_visit_type_impl(visitor, type, ctx);
}
ASTVisitorResult ast_visitor_visit_pattern(const ASTVisitor* visitor, ASTPattern* pattern, void* ctx) {
    return vj::parser::ast_visitor_visit_pattern_impl(visitor, pattern, ctx);
}
ASTVisitorResult ast_visitor_visit_stmt(const ASTVisitor* visitor, ASTStmt* stmt, void* ctx) {
    return vj::parser::ast_visitor_visit_stmt_impl(visitor, stmt, ctx);
}
ASTVisitorResult ast_visitor_visit_decl(const ASTVisitor* visitor, ASTDecl* decl, void* ctx) {
    return vj::parser::ast_visitor_visit_decl_impl(visitor, decl, ctx);
}
void ast_visitor_make_counter(ASTVisitor* visitor, size_t* count_ptr) {
    vj::parser::ast_visitor_make_counter_impl(visitor, count_ptr);
}
void ast_visitor_make_identifier_collector(ASTVisitor* visitor, const char** names, size_t max_names,
                                           size_t* count_ptr) {
    vj::parser::ast_visitor_make_identifier_collector_impl(visitor, names, max_names, count_ptr);
}
void ast_visitor_collector_init(ASTVisitorCollector* collector, void** buffer, size_t capacity) {
    vj::parser::ast_visitor_collector_init_impl(collector, buffer, capacity);
}
bool ast_visitor_collector_add(ASTVisitorCollector* collector, void* node) {
    return vj::parser::ast_visitor_collector_add_impl(collector, node);
}
ASTVisitorResult ast_visitor_visit_all_exprs(const ASTVisitor* visitor, ASTProgram* program, void* ctx) {
    return vj::parser::ast_visitor_visit_all_exprs_impl(visitor, program, ctx);
}
ASTVisitorResult ast_visitor_visit_matching(const ASTVisitor* visitor, ASTProgram* program,
                                            ASTNodePredicate predicate, void* predicate_ctx,
                                            void* visitor_ctx) {
    return vj::parser::ast_visitor_visit_matching_impl(visitor, program, predicate, predicate_ctx,
                                                      visitor_ctx);
}
size_t ast_count_nodes(const ASTProgram* program) {
    return vj::parser::ast_count_nodes(program);
}
size_t ast_count_exprs(const ASTProgram* program) {
    return vj::parser::ast_count_exprs(program);
}
size_t ast_count_stmts(const ASTProgram* program) {
    return vj::parser::ast_count_stmts(program);
}
size_t ast_count_decls(const ASTProgram* program) {
    return vj::parser::ast_count_decls(program);
}
size_t ast_max_depth(const ASTProgram* program) {
    return vj::parser::ast_max_depth(program);
}
bool ast_expr_contains_identifier(const ASTExpr* expr, const char* name) {
    return vj::parser::ast_expr_contains_identifier(expr, name);
}
size_t ast_find_calls(const ASTProgram* program, ASTExpr** calls, size_t max_calls) {
    return vj::parser::ast_find_calls(program, calls, max_calls);
}
size_t ast_find_var_decls(const ASTProgram* program, ASTDecl** decls, size_t max_decls) {
    return vj::parser::ast_find_var_decls(program, decls, max_decls);
}

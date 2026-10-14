#include "vj/ir_builder.hpp"
#include "vj/ir_builder_impl.hpp"

extern "C" {

IRBuilder* ir_builder_create(const char* module_name) {
    return vj::ir::ir_builder_create_impl(module_name);
}
void ir_builder_destroy(IRBuilder* builder) { vj::ir::ir_builder_destroy_impl(builder); }
IRModule* ir_builder_get_module(IRBuilder* builder) {
    return vj::ir::ir_builder_get_module_impl(builder);
}
bool ir_builder_has_error(IRBuilder* builder) {
    return vj::ir::ir_builder_has_error_impl(builder);
}
const char* ir_builder_get_error(IRBuilder* builder) {
    return vj::ir::ir_builder_get_error_impl(builder);
}
bool ir_builder_build_program(IRBuilder* builder, ASTProgram* program, SymbolTable* symbols,
                              VJModuleLoader* module_loader) {
    return vj::ir::ir_builder_build_program_impl(builder, program, symbols, module_loader);
}
void ir_builder_set_prebuilt_stdlib_link(IRBuilder* builder, bool enabled) {
    vj::ir::ir_builder_set_prebuilt_stdlib_link_impl(builder, enabled);
}
void ir_builder_set_installed_bytecode_aggregate(IRBuilder* builder, bool enabled) {
    vj::ir::ir_builder_set_installed_bytecode_aggregate_impl(builder, enabled);
}
void ir_builder_set_bundle_object_mode(IRBuilder* builder, bool enabled) {
    vj::ir::ir_builder_set_bundle_object_mode_impl(builder, enabled);
}
void ir_builder_set_split_app_module(IRBuilder* builder, const char* own_module_path,
                                     bool is_entry) {
    vj::ir::ir_builder_set_split_app_module_impl(builder, own_module_path, is_entry);
}
void ir_builder_set_excluded_function(IRBuilder* builder, const char* function_name,
                                      size_t function_name_length) {
    vj::ir::ir_builder_set_excluded_function_impl(builder, function_name, function_name_length);
}
void ir_builder_set_lazy_function_bodies(IRBuilder* builder, bool enabled) {
    vj::ir::ir_builder_set_lazy_function_bodies_impl(builder, enabled);
}
void ir_builder_set_eager_function_names(IRBuilder* builder,
                                         const char* const* function_names,
                                         size_t function_name_count) {
    vj::ir::ir_builder_set_eager_function_names_impl(
        builder, function_names, function_name_count);
}
void ir_builder_set_transient_lazy_module(IRBuilder* builder, bool enabled) {
    vj::ir::ir_builder_set_transient_lazy_module_impl(builder, enabled);
}
bool ir_builder_materialize_function_body(IRBuilder* builder, ASTDecl* func_decl,
                                          SymbolTable* symbols) {
    return vj::ir::ir_builder_materialize_function_body_impl(builder, func_decl, symbols);
}

bool ir_builder_materialize_function_bodies(IRBuilder* builder, ASTDecl* const* func_decls,
                                            size_t func_decl_count, SymbolTable* symbols) {
    return vj::ir::ir_builder_materialize_function_bodies_impl(
        builder, func_decls, func_decl_count, symbols);
}
bool ir_builder_materialize_function_by_name(
    IRBuilder* builder, const char* function_name,
    IRFunction** materialized_function_out) {
    return vj::ir::ir_builder_materialize_function_by_name_impl(
        builder, function_name, materialized_function_out);
}
bool ir_builder_materialize_reachable_function_bodies(IRBuilder* builder,
                                                       size_t* materialized_count) {
    return vj::ir::ir_builder_materialize_reachable_function_bodies_impl(
        builder, materialized_count);
}
SymbolTable* ir_builder_get_hydrated_module_symbols(IRBuilder* builder,
                                                     const char* module_path) {
    return vj::ir::ir_builder_get_hydrated_module_symbols_impl(builder, module_path);
}
bool ir_module_path_is_prebuilt_stdlib(const char* path) {
    return vj::ir::ir_module_path_is_prebuilt_stdlib_impl(path);
}
IRFunction* ir_builder_build_function(IRBuilder* builder, ASTDecl* func_decl,
                                      SymbolTable* symbols) {
    return vj::ir::ir_builder_build_function_impl(builder, func_decl, symbols);
}
bool ir_builder_translate_stmt(IRBuilder* builder, ASTStmt* stmt, SymbolTable* symbols) {
    return vj::ir::ir_builder_translate_stmt_impl(builder, stmt, symbols);
}
IRValue* ir_builder_translate_expr(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols) {
    return vj::ir::ir_builder_translate_expr_impl(builder, expr, symbols);
}
IRType* ir_builder_ast_type_to_ir(IRBuilder* builder, Type* ast_type) {
    return vj::ir::ir_builder_ast_type_to_ir_impl(builder, ast_type);
}
IRType* ir_builder_get_expr_type(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols) {
    return vj::ir::ir_builder_get_expr_type_impl(builder, expr, symbols);
}

}  // extern "C"

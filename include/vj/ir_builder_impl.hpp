#pragma once

#include "vj/ir_builder.hpp"
#include "vj/module.hpp"

namespace vj::ir {

IRBuilder* ir_builder_create_impl(const char* module_name);
void ir_builder_destroy_impl(IRBuilder* builder);
IRModule* ir_builder_get_module_impl(IRBuilder* builder);
bool ir_builder_has_error_impl(IRBuilder* builder);
const char* ir_builder_get_error_impl(IRBuilder* builder);
bool ir_builder_build_program_impl(IRBuilder* builder, ASTProgram* program,
                                   SymbolTable* symbols, VJModuleLoader* module_loader);
void ir_builder_set_prebuilt_stdlib_link_impl(IRBuilder* builder, bool enabled);
void ir_builder_set_installed_bytecode_aggregate_impl(IRBuilder* builder, bool enabled);
void ir_builder_set_bundle_object_mode_impl(IRBuilder* builder, bool enabled);
void ir_builder_set_split_app_module_impl(IRBuilder* builder, const char* own_module_path,
                                          bool is_entry);
void ir_builder_set_excluded_function_impl(IRBuilder* builder, const char* function_name,
                                           size_t function_name_length);
void ir_builder_set_lazy_function_bodies_impl(IRBuilder* builder, bool enabled);
void ir_builder_set_eager_function_names_impl(IRBuilder* builder,
                                              const char* const* function_names,
                                              size_t function_name_count);
void ir_builder_set_transient_lazy_module_impl(IRBuilder* builder, bool enabled);
bool ir_builder_materialize_function_body_impl(IRBuilder* builder, ASTDecl* func_decl,
                                               SymbolTable* symbols);
bool ir_builder_materialize_function_bodies_impl(IRBuilder* builder,
                                                 ASTDecl* const* func_decls,
                                                 size_t func_decl_count,
                                                 SymbolTable* symbols);
bool ir_builder_materialize_function_by_name_impl(IRBuilder* builder,
                                                  const char* function_name,
                                                  IRFunction** materialized_function_out);
bool ir_builder_materialize_reachable_function_bodies_impl(IRBuilder* builder,
                                                           size_t* materialized_count);
SymbolTable* ir_builder_get_hydrated_module_symbols_impl(IRBuilder* builder,
                                                          const char* module_path);
bool ir_module_path_is_prebuilt_stdlib_impl(const char* path);
IRFunction* ir_builder_build_function_impl(IRBuilder* builder, ASTDecl* func_decl,
                                           SymbolTable* symbols);
bool ir_builder_translate_stmt_impl(IRBuilder* builder, ASTStmt* stmt, SymbolTable* symbols);
IRValue* ir_builder_translate_expr_impl(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols);
IRType* ir_builder_ast_type_to_ir_impl(IRBuilder* builder, Type* ast_type);
IRType* ir_builder_get_expr_type_impl(IRBuilder* builder, ASTExpr* expr, SymbolTable* symbols);

}  // namespace vj::ir

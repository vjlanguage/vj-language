#pragma once

#include "vj/monomorph.hpp"

namespace vj::codegen {

MonomorphContext* monomorph_context_create_impl(Arena* arena, TypeContext* types,
                                                 SymbolTable* symbols, IRModule* module);
void monomorph_context_destroy_impl(MonomorphContext* ctx);
void monomorph_context_reset_impl(MonomorphContext* ctx);
void monomorph_mangle_type_impl(MonomorphContext* ctx, Type* type, char* buffer,
                                 size_t buf_size, size_t* offset);
char* monomorph_mangle_name_impl(MonomorphContext* ctx, const char* base_name,
                                  Type** type_args, size_t arg_count);
uint32_t monomorph_cache_hash_impl(const char* generic_name, Type** type_args,
                                    size_t arg_count);
MonomorphEntry* monomorph_cache_lookup_impl(MonomorphContext* ctx,
                                             const char* generic_name,
                                             Type** type_args, size_t arg_count);
bool monomorph_cache_insert_impl(MonomorphContext* ctx, MonomorphEntry* entry);
IRType* monomorph_type_to_ir_impl(MonomorphContext* ctx, Type* type);
IRFunction* monomorph_get_or_create_function_impl(MonomorphContext* ctx,
                                                    ASTDecl* generic_decl,
                                                    Type** type_args, size_t arg_count);
IRFunction* monomorph_specialize_function_impl(MonomorphContext* ctx,
                                                 ASTDecl* generic_decl,
                                                 Type** type_args, size_t arg_count,
                                                 const char* mangled_name);
bool monomorph_queue_function_impl(MonomorphContext* ctx, ASTDecl* decl,
                                    Type** type_args, size_t arg_count);
bool monomorph_process_pending_impl(MonomorphContext* ctx);
IRType* monomorph_get_or_create_struct_impl(MonomorphContext* ctx, Type* generic_type,
                                             Type** type_args, size_t arg_count);
IRType* monomorph_specialize_struct_impl(MonomorphContext* ctx, Type* instantiated_type);
bool monomorph_resolve_type_args_impl(MonomorphContext* ctx, ASTExpr* call_expr,
                                       Type*** out_types, size_t* out_count);
bool monomorph_infer_type_args_impl(MonomorphContext* ctx, ASTDecl* generic_decl,
                                     Type** arg_types, size_t arg_count,
                                     Type*** out_types, size_t* out_count);
MonomorphStats monomorph_get_stats_impl(MonomorphContext* ctx);
void monomorph_print_stats_impl(MonomorphContext* ctx);
void monomorph_print_cache_impl(MonomorphContext* ctx);
bool monomorph_has_error_impl(MonomorphContext* ctx);
const char* monomorph_get_error_impl(MonomorphContext* ctx);

} // namespace vj::codegen

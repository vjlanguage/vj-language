#include "vj/monomorph.hpp"
#include "vj/monomorph_impl.hpp"

#define VJ_MONOMORPH_INTEROP(ret, name, args, call) \
    ret name args { return vj::codegen::name##_impl call; }

VJ_MONOMORPH_INTEROP(MonomorphContext*, monomorph_context_create,
                     (Arena* arena, TypeContext* types, SymbolTable* symbols, IRModule* module),
                     (arena, types, symbols, module))
VJ_MONOMORPH_INTEROP(void, monomorph_context_destroy, (MonomorphContext* ctx), (ctx))
VJ_MONOMORPH_INTEROP(void, monomorph_context_reset, (MonomorphContext* ctx), (ctx))
VJ_MONOMORPH_INTEROP(void, monomorph_mangle_type,
                     (MonomorphContext* ctx, Type* type, char* buffer, size_t buf_size,
                      size_t* offset), (ctx, type, buffer, buf_size, offset))
VJ_MONOMORPH_INTEROP(char*, monomorph_mangle_name,
                     (MonomorphContext* ctx, const char* base_name, Type** type_args,
                      size_t arg_count), (ctx, base_name, type_args, arg_count))
VJ_MONOMORPH_INTEROP(uint32_t, monomorph_cache_hash,
                     (const char* generic_name, Type** type_args, size_t arg_count),
                     (generic_name, type_args, arg_count))
VJ_MONOMORPH_INTEROP(MonomorphEntry*, monomorph_cache_lookup,
                     (MonomorphContext* ctx, const char* generic_name, Type** type_args,
                      size_t arg_count), (ctx, generic_name, type_args, arg_count))
VJ_MONOMORPH_INTEROP(bool, monomorph_cache_insert,
                     (MonomorphContext* ctx, MonomorphEntry* entry), (ctx, entry))
VJ_MONOMORPH_INTEROP(IRType*, monomorph_type_to_ir,
                     (MonomorphContext* ctx, Type* type), (ctx, type))
VJ_MONOMORPH_INTEROP(IRFunction*, monomorph_get_or_create_function,
                     (MonomorphContext* ctx, ASTDecl* generic_decl, Type** type_args,
                      size_t arg_count), (ctx, generic_decl, type_args, arg_count))
VJ_MONOMORPH_INTEROP(IRFunction*, monomorph_specialize_function,
                     (MonomorphContext* ctx, ASTDecl* generic_decl, Type** type_args,
                      size_t arg_count, const char* mangled_name),
                     (ctx, generic_decl, type_args, arg_count, mangled_name))
VJ_MONOMORPH_INTEROP(bool, monomorph_queue_function,
                     (MonomorphContext* ctx, ASTDecl* decl, Type** type_args, size_t arg_count),
                     (ctx, decl, type_args, arg_count))
VJ_MONOMORPH_INTEROP(bool, monomorph_process_pending, (MonomorphContext* ctx), (ctx))
VJ_MONOMORPH_INTEROP(IRType*, monomorph_get_or_create_struct,
                     (MonomorphContext* ctx, Type* generic_type, Type** type_args,
                      size_t arg_count), (ctx, generic_type, type_args, arg_count))
VJ_MONOMORPH_INTEROP(IRType*, monomorph_specialize_struct,
                     (MonomorphContext* ctx, Type* instantiated_type), (ctx, instantiated_type))
VJ_MONOMORPH_INTEROP(bool, monomorph_resolve_type_args,
                     (MonomorphContext* ctx, ASTExpr* call_expr, Type*** out_types,
                      size_t* out_count), (ctx, call_expr, out_types, out_count))
VJ_MONOMORPH_INTEROP(bool, monomorph_infer_type_args,
                     (MonomorphContext* ctx, ASTDecl* generic_decl, Type** arg_types,
                      size_t arg_count, Type*** out_types, size_t* out_count),
                     (ctx, generic_decl, arg_types, arg_count, out_types, out_count))
VJ_MONOMORPH_INTEROP(MonomorphStats, monomorph_get_stats, (MonomorphContext* ctx), (ctx))
VJ_MONOMORPH_INTEROP(void, monomorph_print_stats, (MonomorphContext* ctx), (ctx))
VJ_MONOMORPH_INTEROP(void, monomorph_print_cache, (MonomorphContext* ctx), (ctx))
VJ_MONOMORPH_INTEROP(bool, monomorph_has_error, (MonomorphContext* ctx), (ctx))
VJ_MONOMORPH_INTEROP(const char*, monomorph_get_error, (MonomorphContext* ctx), (ctx))

#undef VJ_MONOMORPH_INTEROP

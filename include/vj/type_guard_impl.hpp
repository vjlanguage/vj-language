#ifndef VJ_TYPE_GUARD_IMPL_HPP
#define VJ_TYPE_GUARD_IMPL_HPP

#include "vj/type_guard.hpp"

namespace vj::semantic {

bool type_guard_context_init(TypeGuardContext* ctx, Arena* arena, TypeContext* types);
void type_guard_context_destroy(TypeGuardContext* ctx);
void type_guard_enter_scope(TypeGuardContext* ctx);
void type_guard_exit_scope(TypeGuardContext* ctx);
const char* type_guard_kind_name(TypeGuardKind kind);
bool type_guard_build_expression_path(Arena* arena, const ASTExpr* expr,
                                      const char** out_path, size_t* out_path_len);
bool type_guard_is_typeof_check(ASTExpr* expr,
                                const char** out_var_name,
                                const char** out_type_name);
bool type_guard_is_null_check(ASTExpr* expr,
                              const char** out_var_name,
                              bool* out_is_not_null);
bool type_guard_is_is_check(ASTExpr* expr,
                            const char** out_var_name,
                            const char** out_type_name);
TypeGuard* type_guard_extract(TypeGuardContext* ctx, ASTExpr* condition, Arena* arena);
void type_guard_apply(TypeGuardContext* ctx, TypeGuard* guard);
void type_guard_apply_negation(TypeGuardContext* ctx, TypeGuard* guard);
Type* type_guard_lookup_narrowed(TypeGuardContext* ctx,
                                 const char* var_name, size_t var_name_len);
void type_guard_remove_narrowing(TypeGuardContext* ctx,
                                 const char* var_name, size_t var_name_len);
Type* type_narrow_exclude(TypeContext* ctx, Type* union_type,
                          Type* excluded, Arena* arena);
Type* type_narrow_include(Type* union_type, Type* included);
Type* type_remove_null(TypeContext* ctx, Type* type, Arena* arena);
bool type_is_narrowable(Type* type);
const char* type_get_typeof_name(Type* type);
Type* type_from_typeof_name(TypeContext* ctx, const char* type_name);
void type_guard_print(TypeGuard* guard);
void type_guard_print_narrowings(TypeGuardContext* ctx);

} // namespace vj::semantic

#endif

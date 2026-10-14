#include "vj/type_guard.hpp"
#include "vj/type_guard_impl.hpp"

bool type_guard_context_init(TypeGuardContext* ctx, Arena* arena, TypeContext* types) {
    return vj::semantic::type_guard_context_init(ctx, arena, types);
}

void type_guard_context_destroy(TypeGuardContext* ctx) {
    vj::semantic::type_guard_context_destroy(ctx);
}

void type_guard_enter_scope(TypeGuardContext* ctx) {
    vj::semantic::type_guard_enter_scope(ctx);
}

void type_guard_exit_scope(TypeGuardContext* ctx) {
    vj::semantic::type_guard_exit_scope(ctx);
}

TypeGuard* type_guard_extract(TypeGuardContext* ctx, ASTExpr* condition, Arena* arena) {
    return vj::semantic::type_guard_extract(ctx, condition, arena);
}

bool type_guard_build_expression_path(Arena* arena, const ASTExpr* expr,
                                      const char** out_path, size_t* out_path_len) {
    return vj::semantic::type_guard_build_expression_path(arena, expr, out_path, out_path_len);
}

bool type_guard_is_typeof_check(ASTExpr* expr, const char** out_var_name,
                                const char** out_type_name) {
    return vj::semantic::type_guard_is_typeof_check(expr, out_var_name, out_type_name);
}

bool type_guard_is_null_check(ASTExpr* expr, const char** out_var_name,
                              bool* out_is_not_null) {
    return vj::semantic::type_guard_is_null_check(expr, out_var_name, out_is_not_null);
}

bool type_guard_is_is_check(ASTExpr* expr, const char** out_var_name,
                            const char** out_type_name) {
    return vj::semantic::type_guard_is_is_check(expr, out_var_name, out_type_name);
}

void type_guard_apply(TypeGuardContext* ctx, TypeGuard* guard) {
    vj::semantic::type_guard_apply(ctx, guard);
}

void type_guard_apply_negation(TypeGuardContext* ctx, TypeGuard* guard) {
    vj::semantic::type_guard_apply_negation(ctx, guard);
}

Type* type_guard_lookup_narrowed(TypeGuardContext* ctx, const char* var_name,
                                 size_t var_name_len) {
    return vj::semantic::type_guard_lookup_narrowed(ctx, var_name, var_name_len);
}

void type_guard_remove_narrowing(TypeGuardContext* ctx, const char* var_name,
                                 size_t var_name_len) {
    vj::semantic::type_guard_remove_narrowing(ctx, var_name, var_name_len);
}

Type* type_narrow_exclude(TypeContext* ctx, Type* union_type, Type* excluded, Arena* arena) {
    return vj::semantic::type_narrow_exclude(ctx, union_type, excluded, arena);
}

Type* type_narrow_include(Type* union_type, Type* included) {
    return vj::semantic::type_narrow_include(union_type, included);
}

Type* type_remove_null(TypeContext* ctx, Type* type, Arena* arena) {
    return vj::semantic::type_remove_null(ctx, type, arena);
}

bool type_is_narrowable(Type* type) {
    return vj::semantic::type_is_narrowable(type);
}

const char* type_get_typeof_name(Type* type) {
    return vj::semantic::type_get_typeof_name(type);
}

Type* type_from_typeof_name(TypeContext* ctx, const char* type_name) {
    return vj::semantic::type_from_typeof_name(ctx, type_name);
}

const char* type_guard_kind_name(TypeGuardKind kind) {
    return vj::semantic::type_guard_kind_name(kind);
}

void type_guard_print(TypeGuard* guard) {
    vj::semantic::type_guard_print(guard);
}

void type_guard_print_narrowings(TypeGuardContext* ctx) {
    vj::semantic::type_guard_print_narrowings(ctx);
}

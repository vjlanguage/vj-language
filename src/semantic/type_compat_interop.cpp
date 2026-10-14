#include "vj/type_compat.hpp"
#include "vj/type_compat_impl.hpp"
#include "vj/lexer/token_type.hpp"

#define VJ_BOOL(name, args, call) bool name args { return vj::semantic::name##_impl call; }
#define VJ_VOID(name, args, call) void name args { vj::semantic::name##_impl call; }
#define VJ_RESULT(name, args, call) CompatResult name args { return vj::semantic::name##_impl call; }
#define VJ_TYPE(name, args, call) Type* name args { return vj::semantic::name##_impl call; }
#define VJ_COERCION(name, args, call) CoercionKind name args { return vj::semantic::name##_impl call; }
#define VJ_STRING(name, args, call) const char* name args { return vj::semantic::name##_impl call; }

CompatOptions compat_options_default() { return vj::semantic::compat_options_default(); }
CompatOptions compat_options_strict() { return vj::semantic::compat_options_strict(); }
CompatOptions compat_options_permissive() { return vj::semantic::compat_options_permissive(); }

VJ_BOOL(type_compat_init, (TypeCompatChecker* c, TypeContext* t, Arena* a), (c, t, a))
VJ_BOOL(type_compat_init_with_options, (TypeCompatChecker* c, TypeContext* t, Arena* a, CompatOptions o), (c, t, a, o))
VJ_VOID(type_compat_destroy, (TypeCompatChecker* c), (c))
VJ_VOID(type_compat_reset_stats, (TypeCompatChecker* c), (c))
VJ_RESULT(type_compat_check, (TypeCompatChecker* c, const Type* t, const Type* s), (c, t, s))
VJ_RESULT(type_compat_check_context, (TypeCompatChecker* c, const Type* t, const Type* s, CompatContext x), (c, t, s, x))
VJ_BOOL(type_compat_assignable, (TypeCompatChecker* c, const Type* t, const Type* s), (c, t, s))
VJ_BOOL(type_compat_castable, (TypeCompatChecker* c, const Type* t, const Type* s), (c, t, s))
VJ_BOOL(type_compat_equal, (const Type* a, const Type* b), (a, b))
VJ_BOOL(type_compat_is_subtype, (TypeCompatChecker* c, const Type* t, const Type* s), (c, t, s))
VJ_BOOL(type_struct_implements_interface, (TypeCompatChecker* c, const Type* s, const Type* i), (c, s, i))
VJ_BOOL(type_compat_is_supertype, (TypeCompatChecker* c, const Type* t, const Type* s), (c, t, s))
VJ_TYPE(type_compat_join, (TypeCompatChecker* c, const Type* a, const Type* b), (c, a, b))
VJ_TYPE(type_compat_meet, (TypeCompatChecker* c, const Type* a, const Type* b), (c, a, b))
VJ_TYPE(type_compat_common, (TypeCompatChecker* c, Type** ts, size_t n), (c, ts, n))
VJ_RESULT(type_compat_check_array, (TypeCompatChecker* c, const Type* t, const Type* s), (c, t, s))
VJ_RESULT(type_compat_check_function, (TypeCompatChecker* c, const Type* t, const Type* s), (c, t, s))
VJ_RESULT(type_compat_check_struct, (TypeCompatChecker* c, const Type* t, const Type* s), (c, t, s))
VJ_COERCION(type_compat_get_coercion, (TypeCompatChecker* c, const Type* t, const Type* s), (c, t, s))
VJ_BOOL(type_compat_coercion_safe, (CoercionKind x), (x))
VJ_BOOL(type_compat_coercion_requires_cast, (CoercionKind x), (x))
VJ_STRING(type_compat_coercion_name, (CoercionKind x), (x))
VJ_BOOL(type_compat_is_arithmetic, (const Type* t), (t))
VJ_BOOL(type_compat_is_comparable, (const Type* t), (t))
VJ_BOOL(type_compat_is_equatable, (const Type* t), (t))
VJ_BOOL(type_compat_is_logical, (const Type* t), (t))
VJ_BOOL(type_compat_is_indexable, (const Type* t), (t))
VJ_BOOL(type_compat_is_callable, (const Type* t), (t))
VJ_BOOL(type_compat_is_iterable, (const Type* t), (t))
VJ_BOOL(type_compat_is_hashable, (const Type* t), (t))
CompatResult type_compat_check_binary_op(TypeCompatChecker* c, int o, const Type* l,
                                          const Type* r, Type** out) {
    return vj::semantic::type_compat_check_binary_op_impl(
        c, vj::lexer::from_c_token_type(o), l, r, out);
}
CompatResult type_compat_check_unary_op(TypeCompatChecker* c, int o, const Type* x,
                                         Type** out) {
    return vj::semantic::type_compat_check_unary_op_impl(
        c, vj::lexer::from_c_token_type(o), x, out);
}
VJ_STRING(type_compat_level_name, (CompatLevel x), (x))
VJ_STRING(type_compat_context_name, (CompatContext x), (x))
VJ_VOID(type_compat_print_result, (const CompatResult* r), (r))
VJ_VOID(type_compat_print_stats, (const TypeCompatChecker* c), (c))
VJ_RESULT(type_compat_result_ok, (CompatLevel l, CoercionKind c), (l, c))
VJ_RESULT(type_compat_result_error, (const char* r), (r))

#undef VJ_BOOL
#undef VJ_VOID
#undef VJ_RESULT
#undef VJ_TYPE
#undef VJ_COERCION
#undef VJ_STRING

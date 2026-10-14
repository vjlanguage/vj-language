#ifndef VJ_TYPE_COMPAT_IMPL_HPP
#define VJ_TYPE_COMPAT_IMPL_HPP

#include "vj/type_compat.hpp"
#include "vj/lexer/token_type.hpp"

namespace vj::semantic {

CompatOptions compat_options_default();
CompatOptions compat_options_strict();
CompatOptions compat_options_permissive();
bool type_compat_init_impl(TypeCompatChecker*, TypeContext*, Arena*);
bool type_compat_init_with_options_impl(TypeCompatChecker*, TypeContext*, Arena*, CompatOptions);
void type_compat_destroy_impl(TypeCompatChecker*);
void type_compat_reset_stats_impl(TypeCompatChecker*);
CompatResult type_compat_check_impl(TypeCompatChecker*, const Type*, const Type*);
CompatResult type_compat_check_context_impl(TypeCompatChecker*, const Type*, const Type*, CompatContext);
bool type_compat_assignable_impl(TypeCompatChecker*, const Type*, const Type*);
bool type_compat_castable_impl(TypeCompatChecker*, const Type*, const Type*);
bool type_compat_equal_impl(const Type*, const Type*);
bool type_compat_is_subtype_impl(TypeCompatChecker*, const Type*, const Type*);
bool type_struct_implements_interface_impl(TypeCompatChecker*, const Type*, const Type*);
bool type_compat_is_supertype_impl(TypeCompatChecker*, const Type*, const Type*);
Type* type_compat_join_impl(TypeCompatChecker*, const Type*, const Type*);
Type* type_compat_meet_impl(TypeCompatChecker*, const Type*, const Type*);
Type* type_compat_common_impl(TypeCompatChecker*, Type**, size_t);
CompatResult type_compat_check_array_impl(TypeCompatChecker*, const Type*, const Type*);
CompatResult type_compat_check_function_impl(TypeCompatChecker*, const Type*, const Type*);
CompatResult type_compat_check_struct_impl(TypeCompatChecker*, const Type*, const Type*);
CoercionKind type_compat_get_coercion_impl(TypeCompatChecker*, const Type*, const Type*);
bool type_compat_coercion_safe_impl(CoercionKind);
bool type_compat_coercion_requires_cast_impl(CoercionKind);
const char* type_compat_coercion_name_impl(CoercionKind);
bool type_compat_is_arithmetic_impl(const Type*);
bool type_compat_is_comparable_impl(const Type*);
bool type_compat_is_equatable_impl(const Type*);
bool type_compat_is_logical_impl(const Type*);
bool type_compat_is_indexable_impl(const Type*);
bool type_compat_is_callable_impl(const Type*);
bool type_compat_is_iterable_impl(const Type*);
bool type_compat_is_hashable_impl(const Type*);
CompatResult type_compat_check_binary_op_impl(TypeCompatChecker*, vj::lexer::TokenType,
                                              const Type*, const Type*, Type**);
CompatResult type_compat_check_unary_op_impl(TypeCompatChecker*, vj::lexer::TokenType,
                                             const Type*, Type**);
const char* type_compat_level_name_impl(CompatLevel);
const char* type_compat_context_name_impl(CompatContext);
void type_compat_print_result_impl(const CompatResult*);
void type_compat_print_stats_impl(const TypeCompatChecker*);
CompatResult type_compat_result_ok_impl(CompatLevel, CoercionKind);
CompatResult type_compat_result_error_impl(const char*);

} // namespace vj::semantic

#endif

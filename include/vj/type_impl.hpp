#ifndef VJ_TYPE_IMPL_HPP
#define VJ_TYPE_IMPL_HPP

#include "vj/type.hpp"
#include "vj/checked_parameter_environment.hpp"
#include <span>

namespace vj::semantic {

bool type_context_init(TypeContext*, Arena*);
void type_context_destroy(TypeContext*);
Type* type_void(TypeContext*); Type* type_null(TypeContext*); Type* type_bool(TypeContext*);
Type* type_int(TypeContext*); Type* type_float(TypeContext*); Type* type_string(TypeContext*);
Type* type_any(TypeContext*); Type* type_object(TypeContext*); Type* type_never(TypeContext*);
Type* type_unknown(TypeContext*); Type* type_error(TypeContext*);
Type* type_array(TypeContext*, Type*, int64_t);
Type* type_task(TypeContext*, Type*);
Type* type_function(TypeContext*, Type**, size_t, Type*, bool);
void type_function_set_min_arity(Type*, size_t); size_t type_function_min_arity(const Type*);
Type* type_struct(TypeContext*, const char*, size_t, TypeField*, size_t);
Type* type_struct_generic(TypeContext*, const char*, size_t, TypeField*, size_t, TypeParam*, size_t);
bool type_struct_set_defining_module(TypeContext*, Type*, const char*);
bool type_struct_set_declaration_offset(Type*, size_t);
bool type_interface_set_defining_module(TypeContext*, Type*, const char*);
bool type_interface_set_declaration_offset(Type*, size_t);
Type* type_interface(TypeContext*, const char*, size_t, TypeInterfaceMethod*, size_t, TypeInterfaceField*, size_t, Type**, size_t, ASTInterfaceDecl*);
Type* type_interface_generic(TypeContext*, const char*, size_t, TypeInterfaceMethod*, size_t, TypeInterfaceField*, size_t, Type**, size_t, TypeParam*, size_t, ASTInterfaceDecl*);
uint32_t type_interface_id(const Type*);
Type* type_var_new(TypeContext*, const char*);
Type* type_union(TypeContext*, Type**, size_t, const char*, size_t);
Type* type_pointer(TypeContext*, Type*, bool); Type* type_reference(TypeContext*, Type*, bool);
Type* type_alias(TypeContext*, const char*, size_t, Type*, TypeParam*, size_t);
Type* type_alias_resolve(Type*);
TypeSubstitution* type_substitution_create(TypeContext*, const char**, size_t*, Type**, size_t);
Type* type_substitution_lookup(const TypeSubstitution*, const char*, size_t);
Type* type_instantiate(TypeContext*, Type*, std::span<Type* const>);
bool type_instantiation_cache_init(TypeContext*); void type_instantiation_cache_clear(TypeContext*);
void type_instantiation_cache_stats(TypeContext*, size_t*, size_t*);
Type* type_substitute(TypeContext*, Type*, const TypeSubstitution*);
bool type_is_generic(const Type*); bool type_satisfies_constraint(TypeContext*, const Type*, const Type*);
bool type_struct_add_interface(TypeContext*, Type*, Type*);
bool type_struct_add_method(TypeContext*, Type*, const char*, size_t, Type*);
bool type_struct_implements(const Type*, const Type*);
TypeParam* type_struct_type_params(const Type*); size_t type_struct_type_param_count(const Type*);
Type* type_nullable(TypeContext*, Type*); Type* type_const(TypeContext*, Type*);
bool type_is_primitive(const Type*); bool type_is_numeric(const Type*); bool type_is_nullable(const Type*);
bool type_is_const(const Type*); bool type_is_function(const Type*); bool type_is_array(const Type*);
bool type_is_struct(const Type*); bool type_is_union(const Type*); bool type_is_pointer(const Type*);
bool type_is_reference(const Type*); bool type_is_var(const Type*); bool type_is_resolved(const Type*);
bool type_is_error(const Type*); bool type_is_unknown(const Type*);
bool type_equal(const Type*, const Type*); bool type_compatible(const Type*, const Type*);
Type* type_common(TypeContext*, const Type*, const Type*); const char* type_kind_name(TypeKind);
size_t type_to_string(const Type*, char*, size_t); void type_print(const Type*);
size_t type_size(const Type*); size_t type_alignment(const Type*);
bool type_var_resolve(Type*, Type*); Type* type_resolve(Type*); bool type_has_unresolved_vars(const Type*);
Type* type_array_element(const Type*); Type* type_function_return(const Type*);
int64_t type_array_size(const Type*);
size_t type_function_param_count(const Type*); Type* type_function_param(const Type*, size_t);
bool type_function_is_variadic(const Type*); bool type_function_compatible(const Type*, const Type*);
bool type_function_matches_signature(const Type*, Type**, size_t, Type*);
Type* type_function_generic(TypeContext*, TypeParam*, size_t, Type**, size_t, Type*, bool);
const char* type_struct_name(const Type*); size_t type_struct_field_count(const Type*);
const TypeField* type_struct_field(const Type*, size_t); const TypeField* type_struct_find_field(const Type*, const char*, size_t);
size_t type_union_variant_count(const Type*); Type* type_union_variant(const Type*, size_t);
bool type_union_has_variant(const Type*, const Type*);
Type* type_pointer_pointee(const Type*); bool type_pointer_is_nullable(const Type*); bool type_pointer_is_mutable(const Type*);
Type* type_reference_target(const Type*); bool type_reference_is_mutable(const Type*);

} // namespace vj::semantic

#endif

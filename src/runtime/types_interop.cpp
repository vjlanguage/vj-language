/**
 * @file types_interop.cpp
 * @brief C ABI bridge for runtime type registry.
 */
#include "vj/runtime/types_impl.hpp"
#include "vj/types.hpp"
bool vj_types_init(void) {
    return vj::runtime::types_init_impl();
}

void vj_types_shutdown(void) {
    vj::runtime::types_shutdown_impl();
}

uint32_t vj_type_register(const VjTypeInfo* info) {
    return vj::runtime::type_register_impl(info);
}

bool vj_type_update_metadata(uint32_t type_id, const VjTypeInfo* info) {
    return vj::runtime::type_update_metadata_impl(type_id, info);
}

const VjTypeInfo* vj_type_get(uint32_t type_id) {
    return vj::runtime::type_get_impl(type_id);
}

const VjTypeInfo* vj_type_find(const char* name) {
    return vj::runtime::type_find_impl(name);
}

const VjTypeInfo* vj_type_find_by_artifact_identity(uint64_t artifact_identity,
                                                   uint32_t artifact_id) {
    return vj::runtime::type_find_by_artifact_identity_impl(artifact_identity, artifact_id);
}

const VjTypeInfo* vj_type_find_public(const char* name) {
    return vj::runtime::type_find_public_impl(name);
}

bool vj_type_is_public(const VjTypeInfo* type) {
    return vj::runtime::type_is_public_impl(type);
}

uint32_t vj_type_resolve_legacy_id(uint32_t legacy_id) {
    return vj::runtime::type_resolve_legacy_id_impl(legacy_id);
}

const VjTypeInfo* vj_type_find_kind(VjTypeKind kind) {
    return vj::runtime::type_find_kind_impl(kind);
}

uint32_t vj_type_id(const VjTypeInfo* type) {
    return vj::runtime::type_id_impl(type);
}

const char* vj_type_module_name(const VjTypeInfo* type) {
    return vj::runtime::type_module_name_impl(type);
}

uint32_t vj_type_artifact_id(const VjTypeInfo* type) {
    return vj::runtime::type_artifact_id_impl(type);
}

uint64_t vj_type_artifact_identity(const VjTypeInfo* type) {
    return vj::runtime::type_artifact_identity_impl(type);
}

const VjTypeFieldInfo* vj_type_field(const VjTypeInfo* type, size_t index) {
    return vj::runtime::type_field_impl(type, index);
}

const VjTypeFieldInfo* vj_type_find_field(const VjTypeInfo* type, const char* name) {
    return vj::runtime::type_find_field_impl(type, name);
}

const VjTypeMethodInfo* vj_type_method(const VjTypeInfo* type, size_t index) {
    return vj::runtime::type_method_impl(type, index);
}

const VjTypeParameterInfo* vj_type_parameter(const VjTypeInfo* type, size_t index) {
    return vj::runtime::type_parameter_impl(type, index);
}

const VjTypeVariantInfo* vj_type_variant(const VjTypeInfo* type, size_t index) {
    return vj::runtime::type_variant_impl(type, index);
}

uint32_t vj_type_variant_payload_type_id(const VjTypeVariantInfo* variant, size_t index) {
    return vj::runtime::type_variant_payload_type_id_impl(variant, index);
}

uint32_t vj_function_register(const VjFunctionInfo* info) {
    return vj::runtime::function_register_impl(info);
}

bool vj_function_update_metadata(uint32_t function_id, const VjFunctionInfo* info) {
    return vj::runtime::function_update_metadata_impl(function_id, info);
}

const VjFunctionInfo* vj_function_get(uint32_t function_id) {
    return vj::runtime::function_get_impl(function_id);
}

const VjFunctionInfo* vj_function_find_by_artifact(uint64_t artifact_identity, uint32_t artifact_id) {
    return vj::runtime::function_find_by_artifact_impl(artifact_identity, artifact_id);
}

const VjFunctionInfo* vj_function_find_runtime_name(const char* name) {
    return vj::runtime::function_find_runtime_name_impl(name);
}

const VjFunctionInfo* vj_function_find(const char* module_name, const char* name) {
    return vj::runtime::function_find_impl(module_name, name);
}

const VjFunctionInfo* vj_function_find_public(const char* name) {
    return vj::runtime::function_find_public_impl(name);
}

size_t vj_function_public_candidate_count(const char* name) {
    return vj::runtime::function_public_candidate_count_impl(name);
}

const VjFunctionInfo* vj_function_public_candidate(const char* name, size_t index) {
    return vj::runtime::function_public_candidate_impl(name, index);
}

VjFunctionSelectionStatus vj_function_select_public(const char* name, const uint32_t* argument_type_ids, size_t argument_count, uint32_t* out_function_id) {
    return vj::runtime::function_select_public_impl(name, argument_type_ids, argument_count, out_function_id);
}

bool vj_function_is_public(const VjFunctionInfo* function) {
    return vj::runtime::function_is_public_impl(function);
}

uint32_t vj_function_artifact_id(const VjFunctionInfo* function) {
    return vj::runtime::function_artifact_id_impl(function);
}

uint64_t vj_function_artifact_identity(const VjFunctionInfo* function) {
    return vj::runtime::function_artifact_identity_impl(function);
}

const VjFunctionParameterInfo* vj_function_parameter(const VjFunctionInfo* info, size_t index) {
    return vj::runtime::function_parameter_impl(info, index);
}

uint64_t vj_function_profile_enter(uint32_t function_id) {
    return vj::runtime::function_profile_enter_impl(function_id);
}

void vj_function_profile_leave(uint32_t function_id, uint64_t start_time_ns) {
    vj::runtime::function_profile_leave_impl(function_id, start_time_ns);
}

bool vj_function_profile_enabled(void) {
    return vj::runtime::function_profile_enabled_impl();
}

bool vj_function_profile_snapshot(uint32_t function_id, VjFunctionProfileInfo* out) {
    return vj::runtime::function_profile_snapshot_impl(function_id, out);
}

void vj_function_profile_record_allocation(uint32_t function_id, uint64_t slots) {
    vj::runtime::function_profile_record_allocation_impl(function_id, slots);
}

uint32_t vj_module_register(const VjModuleInfo* info) {
    return vj::runtime::module_register_impl(info);
}

bool vj_module_update_metadata(uint32_t module_id, const VjModuleInfo* info) {
    return vj::runtime::module_update_metadata_impl(module_id, info);
}

const VjModuleInfo* vj_module_get(uint32_t module_id) {
    return vj::runtime::module_get_impl(module_id);
}

const VjModuleInfo* vj_module_find(const char* name) {
    return vj::runtime::module_find_impl(name);
}

uint32_t vj_module_artifact_id(const VjModuleInfo* module) {
    return vj::runtime::module_artifact_id_impl(module);
}

uint64_t vj_module_artifact_identity(const VjModuleInfo* module) {
    return vj::runtime::module_artifact_identity_impl(module);
}

const VjModuleExportInfo* vj_module_export(const VjModuleInfo* info, size_t index) {
    return vj::runtime::module_export_impl(info, index);
}

const VjModuleExportInfo* vj_module_find_export(const VjModuleInfo* info, const char* name) {
    return vj::runtime::module_find_export_impl(info, name);
}

const char* vj_type_kind_name(int kind) {
    return vj::runtime::type_kind_name_impl(kind);
}

uint32_t vj_type_void(void) {
    return vj::runtime::type_void_impl();
}

uint32_t vj_type_null(void) {
    return vj::runtime::type_null_impl();
}

uint32_t vj_type_bool(void) {
    return vj::runtime::type_bool_impl();
}

uint32_t vj_type_int(void) {
    return vj::runtime::type_int_impl();
}

uint32_t vj_type_float(void) {
    return vj::runtime::type_float_impl();
}

uint32_t vj_type_string(void) {
    return vj::runtime::type_string_impl();
}

uint32_t vj_type_any(void) {
    return vj::runtime::type_any_impl();
}

bool vj_type_equals(const VjTypeInfo* a, const VjTypeInfo* b) {
    return vj::runtime::type_equals_impl(a, b);
}

bool vj_type_assignable(const VjTypeInfo* target, const VjTypeInfo* source) {
    return vj::runtime::type_assignable_impl(target, source);
}

bool vj_type_is_subtype(const VjTypeInfo* super, const VjTypeInfo* sub) {
    return vj::runtime::type_is_subtype_impl(super, sub);
}

bool vj_type_is_primitive(const VjTypeInfo* type) {
    return vj::runtime::type_is_primitive_impl(type);
}

bool vj_type_is_reference(const VjTypeInfo* type) {
    return vj::runtime::type_is_reference_impl(type);
}

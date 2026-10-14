#pragma once
/** @file types_impl.hpp */
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "vj/types.hpp"
namespace vj::runtime {
bool types_init_impl(void);
void types_shutdown_impl(void);
uint64_t type_metadata_generation_impl();
uint32_t type_register_impl(const VjTypeInfo* info);
bool type_update_metadata_impl(uint32_t type_id, const VjTypeInfo* info);
const VjTypeInfo* type_find_by_module_artifact_impl(const char* module_name,
                                                    uint64_t artifact_identity,
                                                    uint32_t artifact_id);
const VjTypeInfo* type_get_impl(uint32_t type_id);
const VjTypeInfo* type_find_impl(const char* name);
const VjTypeInfo* type_find_by_artifact_identity_impl(uint64_t artifact_identity,
                                                     uint32_t artifact_id);
bool type_bind_artifact_alias_impl(uint64_t artifact_identity, uint32_t artifact_id,
                                   uint32_t canonical_id);
const VjTypeInfo* type_find_public_impl(const char* name);
bool type_is_public_impl(const VjTypeInfo* type);
uint32_t type_resolve_legacy_id_impl(uint32_t legacy_id);
const VjTypeInfo* type_find_kind_impl(VjTypeKind kind);
uint32_t type_id_impl(const VjTypeInfo* type);
const char* type_module_name_impl(const VjTypeInfo* type);
uint32_t type_artifact_id_impl(const VjTypeInfo* type);
uint64_t type_artifact_identity_impl(const VjTypeInfo* type);
const VjTypeFieldInfo* type_field_impl(const VjTypeInfo* type, size_t index);
const VjTypeFieldInfo* type_find_field_impl(const VjTypeInfo* type, const char* name);
const VjTypeMethodInfo* type_method_impl(const VjTypeInfo* type, size_t index);
const VjTypeParameterInfo* type_parameter_impl(const VjTypeInfo* type, size_t index);
const VjTypeVariantInfo* type_variant_impl(const VjTypeInfo* type, size_t index);
uint32_t type_variant_payload_type_id_impl(const VjTypeVariantInfo* variant, size_t index);
uint32_t function_register_impl(const VjFunctionInfo* info);
bool function_update_metadata_impl(uint32_t function_id, const VjFunctionInfo* info);
const VjFunctionInfo* function_find_by_module_artifact_impl(const char* module_name,
                                                             uint64_t artifact_identity,
                                                             uint32_t artifact_id);
const VjFunctionInfo* function_get_impl(uint32_t function_id);
const VjFunctionInfo* function_find_by_artifact_impl(uint64_t artifact_identity, uint32_t artifact_id);
const VjFunctionInfo* function_find_runtime_name_impl(const char* name);
const VjFunctionInfo* function_find_impl(const char* module_name, const char* name);
const VjFunctionInfo* function_find_public_impl(const char* name);
size_t function_public_candidate_count_impl(const char* name);
const VjFunctionInfo* function_public_candidate_impl(const char* name, size_t index);
VjFunctionSelectionStatus function_select_public_impl(const char* name, const uint32_t* argument_type_ids, size_t argument_count, uint32_t* out_function_id);
bool function_is_public_impl(const VjFunctionInfo* function);
uint32_t function_artifact_id_impl(const VjFunctionInfo* function);
uint64_t function_artifact_identity_impl(const VjFunctionInfo* function);
const VjFunctionParameterInfo* function_parameter_impl(const VjFunctionInfo* info, size_t index);
uint64_t function_profile_enter_impl(uint32_t function_id);
void function_profile_leave_impl(uint32_t function_id, uint64_t start_time_ns);
bool function_profile_enabled_impl(void);
bool function_profile_snapshot_impl(uint32_t function_id, VjFunctionProfileInfo* out);
void function_profile_record_allocation_impl(uint32_t function_id, uint64_t slots);
uint32_t module_register_impl(const VjModuleInfo* info);
bool module_update_metadata_impl(uint32_t module_id, const VjModuleInfo* info);
const VjModuleInfo* module_get_impl(uint32_t module_id);
const VjModuleInfo* module_find_impl(const char* name);
uint32_t module_artifact_id_impl(const VjModuleInfo* module);
uint64_t module_artifact_identity_impl(const VjModuleInfo* module);
const VjModuleExportInfo* module_export_impl(const VjModuleInfo* info, size_t index);
const VjModuleExportInfo* module_find_export_impl(const VjModuleInfo* info, const char* name);
const char* type_kind_name_impl(int kind);
uint32_t type_void_impl(void);
uint32_t type_null_impl(void);
uint32_t type_bool_impl(void);
uint32_t type_int_impl(void);
uint32_t type_float_impl(void);
uint32_t type_string_impl(void);
uint32_t type_any_impl(void);
bool type_equals_impl(const VjTypeInfo* a, const VjTypeInfo* b);
bool type_assignable_impl(const VjTypeInfo* target, const VjTypeInfo* source);
bool type_is_subtype_impl(const VjTypeInfo* super, const VjTypeInfo* sub);
bool type_is_primitive_impl(const VjTypeInfo* type);
bool type_is_reference_impl(const VjTypeInfo* type);
}  // namespace vj::runtime

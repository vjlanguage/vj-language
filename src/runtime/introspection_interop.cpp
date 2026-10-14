/**
 * @file introspection_interop.cpp
 * @brief C ABI bridge for runtime introspection.
 */
#include "vj/runtime/introspection_impl.hpp"
#include "vj/introspection.hpp"
bool vj_introspection_value(VjValue value, VjIntrospectionValue* out) {
    return vj::runtime::introspection_value_impl(value, out);
}

const VjTypeInfo* vj_introspection_type_of(VjValue value) {
    return vj::runtime::introspection_type_of_impl(value);
}

const VjTypeInfo* vj_introspection_type_of_authorized(VjValue value, const char* module_name) {
    return vj::runtime::introspection_type_of_authorized_impl(value, module_name);
}

const VjTypeInfo* vj_introspection_type_by_id(uint32_t type_id) {
    return vj::runtime::introspection_type_by_id_impl(type_id);
}

const VjTypeInfo* vj_introspection_type_by_id_authorized(uint32_t type_id, const char* module_name) {
    return vj::runtime::introspection_type_by_id_authorized_impl(type_id, module_name);
}

uint32_t vj_introspection_type_id_by_name_authorized(const char* name, const char* module_name) {
    return vj::runtime::introspection_type_id_by_name_authorized_impl(name, module_name);
}

const char* vj_introspection_type_name_by_id(uint32_t type_id) {
    return vj::runtime::introspection_type_name_by_id_impl(type_id);
}

const char* vj_introspection_kind_by_type_id(uint32_t type_id) {
    return vj::runtime::introspection_kind_by_type_id_impl(type_id);
}

const char* vj_introspection_value_category(VjValue value) {
    return vj::runtime::introspection_value_category_impl(value);
}

uint32_t vj_introspection_type_element_id(uint32_t type_id) {
    return vj::runtime::introspection_type_element_id_impl(type_id);
}

uint32_t vj_introspection_type_key_id(uint32_t type_id) {
    return vj::runtime::introspection_type_key_id_impl(type_id);
}

uint32_t vj_introspection_type_value_id(uint32_t type_id) {
    return vj::runtime::introspection_type_value_id_impl(type_id);
}

uint32_t vj_introspection_type_parent_id(uint32_t type_id) {
    return vj::runtime::introspection_type_parent_id_impl(type_id);
}

size_t vj_introspection_type_parent_count(uint32_t type_id) {
    return vj::runtime::introspection_type_parent_count_impl(type_id);
}

uint32_t vj_introspection_type_parent_id_at(uint32_t type_id, size_t index) {
    return vj::runtime::introspection_type_parent_id_at_impl(type_id, index);
}

size_t vj_introspection_type_reachable_count(uint32_t type_id) {
    return vj::runtime::introspection_type_reachable_count_impl(type_id);
}

uint32_t vj_introspection_type_reachable_id_at(uint32_t type_id, size_t index) {
    return vj::runtime::introspection_type_reachable_id_at_impl(type_id, index);
}

bool vj_introspection_is(VjValue value, uint32_t type_id) {
    return vj::runtime::introspection_is_impl(value, type_id);
}

bool vj_introspection_is_assignable(VjValue value, uint32_t target_type_id) {
    return vj::runtime::introspection_is_assignable_impl(value, target_type_id);
}

bool vj_introspection_coerce(VjValue value, uint32_t target_type_id, VjValue* out) {
    return vj::runtime::introspection_coerce_impl(value, target_type_id, out);
}

size_t vj_introspection_field_count(uint32_t type_id) {
    return vj::runtime::introspection_field_count_impl(type_id);
}

const VjTypeFieldInfo* vj_introspection_field(uint32_t type_id, size_t index) {
    return vj::runtime::introspection_field_impl(type_id, index);
}

size_t vj_introspection_authorized_field_count(uint32_t type_id, const char* module_name) {
    return vj::runtime::introspection_authorized_field_count_impl(type_id, module_name);
}

const VjTypeFieldInfo* vj_introspection_authorized_field(uint32_t type_id, size_t index, const char* module_name) {
    return vj::runtime::introspection_authorized_field_impl(type_id, index, module_name);
}

const char* vj_introspection_field_documentation(uint32_t type_id, size_t index) {
    return vj::runtime::introspection_field_documentation_impl(type_id, index);
}

VjFieldDefaultKind vj_introspection_field_default_kind(uint32_t type_id, size_t index) {
    return vj::runtime::introspection_field_default_kind_impl(type_id, index);
}

uint32_t vj_introspection_field_default_source_line(uint32_t type_id, size_t index) {
    return vj::runtime::introspection_field_default_source_line_impl(type_id, index);
}

uint32_t vj_introspection_field_default_source_column(uint32_t type_id, size_t index) {
    return vj::runtime::introspection_field_default_source_column_impl(type_id, index);
}

uint32_t vj_introspection_field_default_source_offset(uint32_t type_id, size_t index) {
    return vj::runtime::introspection_field_default_source_offset_impl(type_id, index);
}

uint32_t vj_introspection_field_default_source_end_offset(uint32_t type_id, size_t index) {
    return vj::runtime::introspection_field_default_source_end_offset_impl(type_id, index);
}

VjMetadataVisibility vj_introspection_field_visibility(uint32_t type_id, size_t index) {
    return vj::runtime::introspection_field_visibility_impl(type_id, index);
}

uint32_t vj_introspection_type_artifact_id(uint32_t type_id) {
    return vj::runtime::introspection_type_artifact_id_impl(type_id);
}

uint64_t vj_introspection_type_artifact_identity(uint32_t type_id) {
    return vj::runtime::introspection_type_artifact_identity_impl(type_id);
}

const char* vj_introspection_type_documentation(uint32_t type_id) {
    return vj::runtime::introspection_type_documentation_impl(type_id);
}

uint32_t vj_introspection_type_source_start_offset(uint32_t type_id) {
    return vj::runtime::introspection_type_source_start_offset_impl(type_id);
}

uint32_t vj_introspection_type_source_end_offset(uint32_t type_id) {
    return vj::runtime::introspection_type_source_end_offset_impl(type_id);
}

size_t vj_introspection_method_count(uint32_t type_id) {
    return vj::runtime::introspection_method_count_impl(type_id);
}

const VjTypeMethodInfo* vj_introspection_method(uint32_t type_id, size_t index) {
    return vj::runtime::introspection_method_impl(type_id, index);
}

const char* vj_introspection_method_documentation(uint32_t type_id, size_t index) {
    return vj::runtime::introspection_method_documentation_impl(type_id, index);
}

size_t vj_introspection_parameter_count(uint32_t type_id) {
    return vj::runtime::introspection_parameter_count_impl(type_id);
}

const VjTypeParameterInfo* vj_introspection_parameter(uint32_t type_id, size_t index) {
    return vj::runtime::introspection_parameter_impl(type_id, index);
}

uint32_t vj_introspection_parameter_constraint_type_id(uint32_t type_id, size_t index) {
    return vj::runtime::introspection_parameter_constraint_type_id_impl(type_id, index);
}

uint32_t vj_introspection_parameter_default_type_id(uint32_t type_id, size_t index) {
    return vj::runtime::introspection_parameter_default_type_id_impl(type_id, index);
}

size_t vj_introspection_argument_count(uint32_t type_id) {
    return vj::runtime::introspection_argument_count_impl(type_id);
}

const VjTypeArgumentInfo* vj_introspection_argument(uint32_t type_id, size_t index) {
    return vj::runtime::introspection_argument_impl(type_id, index);
}

uint32_t vj_introspection_argument_type_id(uint32_t type_id, size_t index) {
    return vj::runtime::introspection_argument_type_id_impl(type_id, index);
}

size_t vj_introspection_variant_count(uint32_t type_id) {
    return vj::runtime::introspection_variant_count_impl(type_id);
}

const VjTypeVariantInfo* vj_introspection_variant(uint32_t type_id, size_t index) {
    return vj::runtime::introspection_variant_impl(type_id, index);
}

uint32_t vj_introspection_variant_payload_type_id(uint32_t type_id, size_t index) {
    return vj::runtime::introspection_variant_payload_type_id_impl(type_id, index);
}

size_t vj_introspection_variant_payload_count(uint32_t type_id, size_t index) {
    return vj::runtime::introspection_variant_payload_count_impl(type_id, index);
}

uint32_t vj_introspection_variant_payload_type_id_at(uint32_t type_id, size_t variant_index, size_t payload_index) {
    return vj::runtime::introspection_variant_payload_type_id_at_impl(type_id, variant_index, payload_index);
}

uint32_t vj_introspection_function_by_name(const char* name) {
    return vj::runtime::introspection_function_by_name_impl(name);
}

uint32_t vj_introspection_function_by_runtime_name(const char* name) {
    return vj::runtime::introspection_function_by_runtime_name_impl(name);
}

size_t vj_introspection_function_candidate_count(const char* name) {
    return vj::runtime::introspection_function_candidate_count_impl(name);
}

uint32_t vj_introspection_function_candidate_id(const char* name, size_t index) {
    return vj::runtime::introspection_function_candidate_id_impl(name, index);
}

VjFunctionSelectionStatus vj_introspection_function_select(const char* name, const uint32_t* argument_type_ids, size_t argument_count, uint32_t* out_function_id) {
    return vj::runtime::introspection_function_select_impl(name, argument_type_ids, argument_count, out_function_id);
}

const VjFunctionInfo* vj_introspection_function(uint32_t function_id) {
    return vj::runtime::introspection_function_impl(function_id);
}

const char* vj_introspection_function_name(uint32_t function_id) {
    return vj::runtime::introspection_function_name_impl(function_id);
}

uint32_t vj_introspection_function_return_type_id(uint32_t function_id) {
    return vj::runtime::introspection_function_return_type_id_impl(function_id);
}

uint32_t vj_introspection_function_flags(uint32_t function_id) {
    return vj::runtime::introspection_function_flags_impl(function_id);
}

const char* vj_introspection_function_source_file(uint32_t function_id) {
    return vj::runtime::introspection_function_source_file_impl(function_id);
}

uint32_t vj_introspection_function_source_start_offset(uint32_t function_id) {
    return vj::runtime::introspection_function_source_start_offset_impl(function_id);
}

uint32_t vj_introspection_function_source_end_offset(uint32_t function_id) {
    return vj::runtime::introspection_function_source_end_offset_impl(function_id);
}

const char* vj_introspection_function_documentation(uint32_t function_id) {
    return vj::runtime::introspection_function_documentation_impl(function_id);
}

size_t vj_introspection_function_debug_line_count(uint32_t function_id) {
    return vj::runtime::introspection_function_debug_line_count_impl(function_id);
}

const VjFunctionDebugLineInfo* vj_introspection_function_debug_line(uint32_t function_id, size_t index) {
    return vj::runtime::introspection_function_debug_line_impl(function_id, index);
}

size_t vj_introspection_function_debug_local_count(uint32_t function_id) {
    return vj::runtime::introspection_function_debug_local_count_impl(function_id);
}

const VjFunctionDebugLocalInfo* vj_introspection_function_debug_local(uint32_t function_id, size_t index) {
    return vj::runtime::introspection_function_debug_local_impl(function_id, index);
}

size_t vj_introspection_function_capture_count(uint32_t function_id) {
    return vj::runtime::introspection_function_capture_count_impl(function_id);
}

const VjFunctionCaptureInfo* vj_introspection_function_capture(uint32_t function_id, size_t index) {
    return vj::runtime::introspection_function_capture_impl(function_id, index);
}

uint32_t vj_introspection_function_artifact_id(uint32_t function_id) {
    return vj::runtime::introspection_function_artifact_id_impl(function_id);
}

uint64_t vj_introspection_function_artifact_identity(uint32_t function_id) {
    return vj::runtime::introspection_function_artifact_identity_impl(function_id);
}

uint8_t vj_introspection_function_metadata_profile(uint32_t function_id) {
    return vj::runtime::introspection_function_metadata_profile_impl(function_id);
}

bool vj_introspection_function_profile(uint32_t function_id, VjFunctionProfileInfo* out) {
    return vj::runtime::introspection_function_profile_impl(function_id, out);
}

uint64_t vj_introspection_function_call_count(uint32_t function_id) {
    return vj::runtime::introspection_function_call_count_impl(function_id);
}

uint64_t vj_introspection_function_total_time_ns(uint32_t function_id) {
    return vj::runtime::introspection_function_total_time_ns_impl(function_id);
}

bool vj_introspection_function_is_callable(uint32_t function_id) {
    return vj::runtime::introspection_function_is_callable_impl(function_id);
}

VjMetadataVisibility vj_introspection_function_visibility(uint32_t function_id) {
    return vj::runtime::introspection_function_visibility_impl(function_id);
}

size_t vj_introspection_function_parameter_count(uint32_t function_id) {
    return vj::runtime::introspection_function_parameter_count_impl(function_id);
}

const VjFunctionParameterInfo* vj_introspection_function_parameter(uint32_t function_id, size_t index) {
    return vj::runtime::introspection_function_parameter_impl(function_id, index);
}

VjFunctionDefaultKind vj_introspection_function_parameter_default_kind(uint32_t function_id, size_t index) {
    return vj::runtime::introspection_function_parameter_default_kind_impl(function_id, index);
}

uint32_t vj_introspection_function_parameter_default_source_line(uint32_t function_id, size_t index) {
    return vj::runtime::introspection_function_parameter_default_source_line_impl(function_id, index);
}

uint32_t vj_introspection_function_parameter_default_source_column(uint32_t function_id, size_t index) {
    return vj::runtime::introspection_function_parameter_default_source_column_impl(function_id, index);
}

uint32_t vj_introspection_function_parameter_default_source_offset(uint32_t function_id, size_t index) {
    return vj::runtime::introspection_function_parameter_default_source_offset_impl(function_id, index);
}

uint32_t vj_introspection_function_parameter_default_source_end_offset(uint32_t function_id, size_t index) {
    return vj::runtime::introspection_function_parameter_default_source_end_offset_impl(function_id, index);
}

VjValue vj_introspection_field_get(VjValue receiver, uint32_t type_id, size_t index, const char** error_code) {
    return vj::runtime::introspection_field_get_impl(receiver, type_id, index, error_code);
}

VjValue vj_introspection_field_get_authorized(VjValue receiver, uint32_t type_id, size_t index, const char* module_name, const char** error_code) {
    return vj::runtime::introspection_field_get_authorized_impl(receiver, type_id, index, module_name, error_code);
}

bool vj_introspection_field_set(VjValue receiver, uint32_t type_id, size_t index, VjValue value, const char** error_code) {
    return vj::runtime::introspection_field_set_impl(receiver, type_id, index, value, error_code);
}

bool vj_introspection_field_set_authorized(VjValue receiver, uint32_t type_id, size_t index, VjValue value, const char* module_name, const char** error_code) {
    return vj::runtime::introspection_field_set_authorized_impl(receiver, type_id, index, value, module_name, error_code);
}

uint32_t vj_introspection_module_by_name(const char* name) {
    return vj::runtime::introspection_module_by_name_impl(name);
}

uint32_t vj_introspection_module_of_type(uint32_t type_id) {
    return vj::runtime::introspection_module_of_type_impl(type_id);
}

const VjModuleInfo* vj_introspection_module(uint32_t module_id) {
    return vj::runtime::introspection_module_impl(module_id);
}

const char* vj_introspection_module_path(uint32_t module_id) {
    return vj::runtime::introspection_module_path_impl(module_id);
}

const char* vj_introspection_module_documentation(uint32_t module_id) {
    return vj::runtime::introspection_module_documentation_impl(module_id);
}

size_t vj_introspection_module_source_length(uint32_t module_id) {
    return vj::runtime::introspection_module_source_length_impl(module_id);
}

uint64_t vj_introspection_module_source_identity(uint32_t module_id) {
    return vj::runtime::introspection_module_source_identity_impl(module_id);
}

bool vj_introspection_module_source_slice(uint32_t module_id, size_t start, size_t end, const uint8_t** data, size_t* length) {
    return vj::runtime::introspection_module_source_slice_impl(module_id, start, end, data, length);
}

uint32_t vj_introspection_module_artifact_id(uint32_t module_id) {
    return vj::runtime::introspection_module_artifact_id_impl(module_id);
}

uint64_t vj_introspection_module_artifact_identity(uint32_t module_id) {
    return vj::runtime::introspection_module_artifact_identity_impl(module_id);
}

size_t vj_introspection_module_export_count(uint32_t module_id) {
    return vj::runtime::introspection_module_export_count_impl(module_id);
}

const VjModuleExportInfo* vj_introspection_module_export(uint32_t module_id, size_t index) {
    return vj::runtime::introspection_module_export_impl(module_id, index);
}

const char* vj_introspection_module_export_origin_module(uint32_t module_id, size_t index) {
    return vj::runtime::introspection_module_export_origin_module_impl(module_id, index);
}

const char* vj_introspection_module_export_origin_name(uint32_t module_id, size_t index) {
    return vj::runtime::introspection_module_export_origin_name_impl(module_id, index);
}

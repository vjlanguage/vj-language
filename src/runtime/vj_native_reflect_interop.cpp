/** @file vj_native_reflect_interop.cpp */
#include "vj/runtime/vj_native_reflect_impl.hpp"

extern "C" {
int64_t vj_reflect_type_by_name(const VjNativeString* name) {
    return vj::runtime::native_reflect_type_by_name_impl(name);
}
int64_t vj_reflect_type_artifact_id(int64_t type_id) {
    return vj::runtime::native_reflect_type_artifact_id_impl(type_id);
}
int64_t vj_reflect_type_artifact_identity(int64_t type_id) {
    return vj::runtime::native_reflect_type_artifact_identity_impl(type_id);
}
VjNativeString* vj_reflect_type_name_by_id(int64_t type_id) {
    return vj::runtime::native_reflect_type_name_by_id_impl(type_id);
}
VjNativeString* vj_reflect_kind_by_type_id(int64_t type_id) {
    return vj::runtime::native_reflect_kind_by_type_id_impl(type_id);
}
int64_t vj_reflect_type_element_id(int64_t type_id) {
    return vj::runtime::native_reflect_type_element_id_impl(type_id);
}
int64_t vj_reflect_type_key_id(int64_t type_id) {
    return vj::runtime::native_reflect_type_key_id_impl(type_id);
}
int64_t vj_reflect_type_value_id(int64_t type_id) {
    return vj::runtime::native_reflect_type_value_id_impl(type_id);
}
int64_t vj_reflect_type_parent_id(int64_t type_id) {
    return vj::runtime::native_reflect_type_parent_id_impl(type_id);
}
int64_t vj_reflect_type_parent_count(int64_t type_id) {
    return vj::runtime::native_reflect_type_parent_count_impl(type_id);
}
int64_t vj_reflect_type_parent_id_at(int64_t type_id, int64_t index) {
    return vj::runtime::native_reflect_type_parent_id_at_impl(type_id, index);
}
int64_t vj_reflect_type_reachable_count(int64_t type_id) {
    return vj::runtime::native_reflect_type_reachable_count_impl(type_id);
}
int64_t vj_reflect_type_reachable_id_at(int64_t type_id, int64_t index) {
    return vj::runtime::native_reflect_type_reachable_id_at_impl(type_id, index);
}
VjNativeString* vj_reflect_type_documentation(int64_t type_id) {
    return vj::runtime::native_reflect_type_documentation_impl(type_id);
}
int64_t vj_reflect_type_source_start_offset(int64_t type_id) {
    return vj::runtime::native_reflect_type_source_start_offset_impl(type_id);
}
int64_t vj_reflect_type_source_end_offset(int64_t type_id) {
    return vj::runtime::native_reflect_type_source_end_offset_impl(type_id);
}
int64_t vj_reflect_field_count(int64_t type_id) {
    return vj::runtime::native_reflect_field_count_impl(type_id);
}
VjNativeString* vj_reflect_field_name(int64_t type_id, int64_t index) {
    return vj::runtime::native_reflect_field_name_impl(type_id, index);
}
VjNativeString* vj_reflect_field_documentation(int64_t type_id, int64_t index) {
    return vj::runtime::native_reflect_field_documentation_impl(type_id, index);
}
int64_t vj_reflect_field_default_kind(int64_t type_id, int64_t index) {
    return vj::runtime::native_reflect_field_default_kind_impl(type_id, index);
}
int64_t vj_reflect_field_default_source_line(int64_t type_id, int64_t index) {
    return vj::runtime::native_reflect_field_default_source_line_impl(type_id, index);
}
int64_t vj_reflect_field_default_source_column(int64_t type_id, int64_t index) {
    return vj::runtime::native_reflect_field_default_source_column_impl(type_id, index);
}
int64_t vj_reflect_field_default_source_offset(int64_t type_id, int64_t index) {
    return vj::runtime::native_reflect_field_default_source_offset_impl(type_id, index);
}
int64_t vj_reflect_field_default_source_end_offset(int64_t type_id, int64_t index) {
    return vj::runtime::native_reflect_field_default_source_end_offset_impl(type_id, index);
}
VjNativeString* vj_reflect_method_documentation(int64_t type_id, int64_t index) {
    return vj::runtime::native_reflect_method_documentation_impl(type_id, index);
}
int64_t vj_reflect_field_type_id(int64_t type_id, int64_t index) {
    return vj::runtime::native_reflect_field_type_id_impl(type_id, index);
}
int64_t vj_reflect_field_visibility(int64_t type_id, int64_t index) {
    return vj::runtime::native_reflect_field_visibility_impl(type_id, index);
}
int64_t vj_reflect_method_count(int64_t type_id) {
    return vj::runtime::native_reflect_method_count_impl(type_id);
}
VjNativeString* vj_reflect_method_name(int64_t type_id, int64_t index) {
    return vj::runtime::native_reflect_method_name_impl(type_id, index);
}
int64_t vj_reflect_method_function_id(int64_t type_id, int64_t index) {
    return vj::runtime::native_reflect_method_function_id_impl(type_id, index);
}
int64_t vj_reflect_parameter_count(int64_t type_id) {
    return vj::runtime::native_reflect_parameter_count_impl(type_id);
}
VjNativeString* vj_reflect_parameter_name(int64_t type_id, int64_t index) {
    return vj::runtime::native_reflect_parameter_name_impl(type_id, index);
}
int64_t vj_reflect_parameter_constraint_type_id(int64_t type_id, int64_t index) {
    return vj::runtime::native_reflect_parameter_constraint_type_id_impl(type_id, index);
}
int64_t vj_reflect_parameter_default_type_id(int64_t type_id, int64_t index) {
    return vj::runtime::native_reflect_parameter_default_type_id_impl(type_id, index);
}
int64_t vj_reflect_argument_count(int64_t type_id) {
    return vj::runtime::native_reflect_argument_count_impl(type_id);
}
int64_t vj_reflect_argument_type_id(int64_t type_id, int64_t index) {
    return vj::runtime::native_reflect_argument_type_id_impl(type_id, index);
}
int64_t vj_reflect_variant_count(int64_t type_id) {
    return vj::runtime::native_reflect_variant_count_impl(type_id);
}
VjNativeString* vj_reflect_variant_name(int64_t type_id, int64_t index) {
    return vj::runtime::native_reflect_variant_name_impl(type_id, index);
}
int64_t vj_reflect_variant_payload_type_id(int64_t type_id, int64_t index) {
    return vj::runtime::native_reflect_variant_payload_type_id_impl(type_id, index);
}
int64_t vj_reflect_variant_payload_count(int64_t type_id, int64_t index) {
    return vj::runtime::native_reflect_variant_payload_count_impl(type_id, index);
}
int64_t vj_reflect_variant_payload_type_id_at(int64_t type_id, int64_t index,
                                              int64_t payload_index) {
    return vj::runtime::native_reflect_variant_payload_type_id_at_impl(type_id, index,
                                                                        payload_index);
}
VjNativeString* vj_reflect_function_name(int64_t function_id) {
    return vj::runtime::native_reflect_function_name_impl(function_id);
}
int64_t vj_reflect_function_return_type_id(int64_t function_id) {
    return vj::runtime::native_reflect_function_return_type_id_impl(function_id);
}
int64_t vj_reflect_function_flags(int64_t function_id) {
    return vj::runtime::native_reflect_function_flags_impl(function_id);
}
VjNativeString* vj_reflect_function_source_file(int64_t function_id) {
    return vj::runtime::native_reflect_function_source_file_impl(function_id);
}
int64_t vj_reflect_function_source_start_offset(int64_t function_id) {
    return vj::runtime::native_reflect_function_source_start_offset_impl(function_id);
}
int64_t vj_reflect_function_source_end_offset(int64_t function_id) {
    return vj::runtime::native_reflect_function_source_end_offset_impl(function_id);
}
VjNativeString* vj_reflect_function_documentation(int64_t function_id) {
    return vj::runtime::native_reflect_function_documentation_impl(function_id);
}
int64_t vj_reflect_function_debug_line_count(int64_t function_id) {
    return vj::runtime::native_reflect_function_debug_line_count_impl(function_id);
}
int64_t vj_reflect_function_debug_pc(int64_t function_id, int64_t index) {
    return vj::runtime::native_reflect_function_debug_pc_impl(function_id, index);
}
int64_t vj_reflect_function_debug_line(int64_t function_id, int64_t index) {
    return vj::runtime::native_reflect_function_debug_line_impl(function_id, index);
}
int64_t vj_reflect_function_visibility(int64_t function_id) {
    return vj::runtime::native_reflect_function_visibility_impl(function_id);
}
int64_t vj_reflect_function_parameter_count(int64_t function_id) {
    return vj::runtime::native_reflect_function_parameter_count_impl(function_id);
}
VjNativeString* vj_reflect_function_parameter_name(int64_t function_id, int64_t index) {
    return vj::runtime::native_reflect_function_parameter_name_impl(function_id, index);
}
int64_t vj_reflect_function_parameter_type_id(int64_t function_id, int64_t index) {
    return vj::runtime::native_reflect_function_parameter_type_id_impl(function_id, index);
}
int64_t vj_reflect_function_parameter_flags(int64_t function_id, int64_t index) {
    return vj::runtime::native_reflect_function_parameter_flags_impl(function_id, index);
}
int64_t vj_reflect_function_parameter_default_kind(int64_t function_id, int64_t index) {
    return vj::runtime::native_reflect_function_parameter_default_kind_impl(function_id, index);
}
int64_t vj_reflect_function_parameter_default_source_line(int64_t function_id, int64_t index) {
    return vj::runtime::native_reflect_function_parameter_default_source_line_impl(function_id, index);
}
int64_t vj_reflect_function_parameter_default_source_column(int64_t function_id, int64_t index) {
    return vj::runtime::native_reflect_function_parameter_default_source_column_impl(function_id, index);
}
int64_t vj_reflect_function_parameter_default_source_offset(int64_t function_id, int64_t index) {
    return vj::runtime::native_reflect_function_parameter_default_source_offset_impl(function_id, index);
}
int64_t vj_reflect_function_parameter_default_source_end_offset(int64_t function_id, int64_t index) {
    return vj::runtime::native_reflect_function_parameter_default_source_end_offset_impl(function_id, index);
}
int64_t vj_reflect_function_artifact_id(int64_t function_id) {
    return vj::runtime::native_reflect_function_artifact_id_impl(function_id);
}
int64_t vj_reflect_function_artifact_identity(int64_t function_id) {
    return vj::runtime::native_reflect_function_artifact_identity_impl(function_id);
}
bool vj_reflect_function_is_callable(int64_t function_id) {
    return vj::runtime::native_reflect_function_is_callable_impl(function_id);
}
int64_t vj_reflect_function_call_count(int64_t function_id) {
    return vj::runtime::native_reflect_function_call_count_impl(function_id);
}
int64_t vj_reflect_function_total_time_ns(int64_t function_id) {
    return vj::runtime::native_reflect_function_total_time_ns_impl(function_id);
}
int64_t vj_reflect_function_by_name(const VjNativeString* name) {
    return vj::runtime::native_reflect_function_by_name_impl(name);
}
int64_t vj_reflect_function_candidate_count(const VjNativeString* name) {
    return vj::runtime::native_reflect_function_candidate_count_impl(name);
}
int64_t vj_reflect_function_candidate_id(const VjNativeString* name, int64_t index) {
    return vj::runtime::native_reflect_function_candidate_id_impl(name, index);
}
int64_t vj_reflect_function_select(const VjNativeString* name, int64_t values_bits) {
    return vj::runtime::native_reflect_function_select_impl(name, values_bits);
}
int64_t vj_reflect_field_get(int64_t type_id, int64_t index, int64_t receiver_bits) {
    return vj::runtime::native_reflect_field_get_impl(type_id, index, receiver_bits);
}
int64_t vj_reflect_authorized_field_get(int64_t type_id, int64_t index, int64_t receiver_bits) {
    return vj::runtime::native_reflect_authorized_field_get_impl(type_id, index, receiver_bits);
}
int64_t vj_reflect_field_set(int64_t type_id, int64_t index, int64_t receiver_bits,
                             int64_t value_bits) {
    return vj::runtime::native_reflect_field_set_impl(type_id, index, receiver_bits, value_bits);
}
int64_t vj_reflect_authorized_field_set(int64_t type_id, int64_t index, int64_t receiver_bits,
                                        int64_t value_bits) {
    return vj::runtime::native_reflect_authorized_field_set_impl(type_id, index, receiver_bits,
                                                                  value_bits);
}
int64_t vj_reflect_construct(int64_t type_id, int64_t values_bits) {
    return vj::runtime::native_reflect_construct_impl(type_id, values_bits);
}
int64_t vj_reflect_function_debug_local_count(int64_t function_id) {
    return vj::runtime::native_reflect_function_debug_local_count_impl(function_id);
}
VjNativeString* vj_reflect_function_debug_local_name(int64_t function_id, int64_t index) {
    return vj::runtime::native_reflect_function_debug_local_name_impl(function_id, index);
}
int64_t vj_reflect_function_debug_local_type_index(int64_t function_id, int64_t index) {
    return vj::runtime::native_reflect_function_debug_local_type_index_impl(function_id, index);
}
int64_t vj_reflect_function_debug_local_type_id(int64_t function_id, int64_t index) {
    return vj::runtime::native_reflect_function_debug_local_type_id_impl(function_id, index);
}
int64_t vj_reflect_function_debug_local_slot(int64_t function_id, int64_t index) {
    return vj::runtime::native_reflect_function_debug_local_slot_impl(function_id, index);
}
int64_t vj_reflect_function_debug_local_start_pc(int64_t function_id, int64_t index) {
    return vj::runtime::native_reflect_function_debug_local_start_pc_impl(function_id, index);
}
int64_t vj_reflect_function_debug_local_end_pc(int64_t function_id, int64_t index) {
    return vj::runtime::native_reflect_function_debug_local_end_pc_impl(function_id, index);
}
int64_t vj_reflect_function_capture_count(int64_t function_id) {
    return vj::runtime::native_reflect_function_capture_count_impl(function_id);
}
VjNativeString* vj_reflect_function_capture_name(int64_t function_id, int64_t index) {
    return vj::runtime::native_reflect_function_capture_name_impl(function_id, index);
}
int64_t vj_reflect_function_capture_type_id(int64_t function_id, int64_t index) {
    return vj::runtime::native_reflect_function_capture_type_id_impl(function_id, index);
}
int64_t vj_reflect_frame_count(void) {
    return vj::runtime::native_reflect_frame_count_impl();
}
int64_t vj_reflect_frame_function_id(int64_t depth) {
    return vj::runtime::native_reflect_frame_function_id_impl(depth);
}
VjNativeString* vj_reflect_frame_name(int64_t depth) {
    return vj::runtime::native_reflect_frame_name_impl(depth);
}
VjNativeString* vj_reflect_frame_source_file(int64_t depth) {
    return vj::runtime::native_reflect_frame_source_file_impl(depth);
}
int64_t vj_reflect_frame_local_count(int64_t depth) {
    return vj::runtime::native_reflect_frame_local_count_impl(depth);
}
VjNativeString* vj_reflect_frame_local_name(int64_t depth, int64_t index) {
    return vj::runtime::native_reflect_frame_local_name_impl(depth, index);
}
int64_t vj_reflect_frame_local_value(int64_t depth, int64_t index) {
    return vj::runtime::native_reflect_frame_local_value_impl(depth, index);
}
int64_t vj_reflect_frame_capture_count(int64_t depth) {
    return vj::runtime::native_reflect_frame_capture_count_impl(depth);
}
VjNativeString* vj_reflect_frame_capture_name(int64_t depth, int64_t index) {
    return vj::runtime::native_reflect_frame_capture_name_impl(depth, index);
}
int64_t vj_reflect_frame_capture_value(int64_t depth, int64_t index) {
    return vj::runtime::native_reflect_frame_capture_value_impl(depth, index);
}
int64_t vj_reflect_call0(int64_t callable_bits) {
    return vj::runtime::native_reflect_call0_impl(callable_bits);
}
int64_t vj_reflect_call1(int64_t callable_bits, int64_t arg_bits) {
    return vj::runtime::native_reflect_call1_impl(callable_bits, arg_bits);
}
int64_t vj_reflect_call(int64_t callable_bits, int64_t values_bits) {
    return vj::runtime::native_reflect_call_impl(callable_bits, values_bits);
}
int64_t vj_reflect_method_call(int64_t type_id, int64_t method_index,
                               int64_t receiver_bits, int64_t values_bits) {
    return vj::runtime::native_reflect_method_call_impl(
        type_id, method_index, receiver_bits, values_bits);
}
int64_t vj_reflect_call_by_name(const VjNativeString* name, int64_t values_bits) {
    return vj::runtime::native_reflect_call_by_name_impl(name, values_bits);
}
int64_t vj_reflect_type_id(int64_t value_bits) {
    return vj::runtime::native_reflect_type_id_impl(value_bits);
}
VjNativeString* vj_reflect_definition_module(void) {
    return vj::runtime::native_reflect_definition_module_public_impl();
}
int64_t vj_reflect_type_id_authorized(int64_t value_bits) {
    return vj::runtime::native_reflect_type_id_authorized_impl(value_bits);
}
int64_t vj_reflect_type_by_name_authorized(const VjNativeString* name) {
    return vj::runtime::native_reflect_type_by_name_authorized_impl(name);
}
int64_t vj_reflect_authorized_field_count(int64_t type_id) {
    return vj::runtime::native_reflect_authorized_field_count_impl(type_id);
}
VjNativeString* vj_reflect_type_name(int64_t value_bits) {
    return vj::runtime::native_reflect_type_name_impl(value_bits);
}
VjNativeString* vj_reflect_kind_of(int64_t value_bits) {
    return vj::runtime::native_reflect_kind_of_impl(value_bits);
}
VjNativeString* vj_reflect_value_category(int64_t value_bits) {
    return vj::runtime::native_reflect_value_category_impl(value_bits);
}
bool vj_reflect_is(int64_t value_bits, int64_t type_id) {
    return vj::runtime::native_reflect_is_impl(value_bits, type_id);
}
bool vj_reflect_is_assignable(int64_t value_bits, int64_t target_type_id) {
    return vj::runtime::native_reflect_is_assignable_public_impl(value_bits, target_type_id);
}
int64_t vj_reflect_module_by_name(const VjNativeString* name) {
    return vj::runtime::native_reflect_module_by_name_impl(name);
}
int64_t vj_reflect_module_of_type(int64_t type_id) {
    return vj::runtime::native_reflect_module_of_type_impl(type_id);
}
VjNativeString* vj_reflect_module_name(int64_t module_id) {
    return vj::runtime::native_reflect_module_name_impl(module_id);
}
VjNativeString* vj_reflect_module_path(int64_t module_id) {
    return vj::runtime::native_reflect_module_path_impl(module_id);
}
VjNativeString* vj_reflect_module_documentation(int64_t module_id) {
    return vj::runtime::native_reflect_module_documentation_impl(module_id);
}
int64_t vj_reflect_module_source_length(int64_t module_id) {
    return vj::runtime::native_reflect_module_source_length_impl(module_id);
}
int64_t vj_reflect_module_source_identity(int64_t module_id) {
    return vj::runtime::native_reflect_module_source_identity_impl(module_id);
}
VjNativeString* vj_reflect_module_source_slice(int64_t module_id, int64_t start, int64_t end) {
    return vj::runtime::native_reflect_module_source_slice_impl(module_id, start, end);
}
int64_t vj_reflect_module_artifact_id(int64_t module_id) {
    return vj::runtime::native_reflect_module_artifact_id_impl(module_id);
}
int64_t vj_reflect_module_artifact_identity(int64_t module_id) {
    return vj::runtime::native_reflect_module_artifact_identity_impl(module_id);
}
int64_t vj_reflect_module_export_count(int64_t module_id) {
    return vj::runtime::native_reflect_module_export_count_impl(module_id);
}
VjNativeString* vj_reflect_module_export_name(int64_t module_id, int64_t index) {
    return vj::runtime::native_reflect_module_export_name_impl(module_id, index);
}
VjNativeString* vj_reflect_module_export_origin_module(int64_t module_id, int64_t index) {
    return vj::runtime::native_reflect_module_export_origin_module_impl(module_id, index);
}
VjNativeString* vj_reflect_module_export_origin_name(int64_t module_id, int64_t index) {
    return vj::runtime::native_reflect_module_export_origin_name_impl(module_id, index);
}
int64_t vj_reflect_module_export_kind(int64_t module_id, int64_t index) {
    return vj::runtime::native_reflect_module_export_kind_impl(module_id, index);
}
int64_t vj_reflect_module_export_type_id(int64_t module_id, int64_t index) {
    return vj::runtime::native_reflect_module_export_type_id_impl(module_id, index);
}
int64_t vj_reflect_module_export_function_id(int64_t module_id, int64_t index) {
    return vj::runtime::native_reflect_module_export_function_id_impl(module_id, index);
}
}

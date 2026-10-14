#pragma once

#include <stdint.h>

struct VjNativeString;
struct VjTypeInfo;
struct VjFunctionInfo;

namespace vj::runtime {

int64_t native_reflect_type_by_name_impl(const VjNativeString* name);
int64_t native_reflect_type_artifact_id_impl(int64_t type_id);
int64_t native_reflect_type_artifact_identity_impl(int64_t type_id);
VjNativeString* native_reflect_type_name_by_id_impl(int64_t type_id);
VjNativeString* native_reflect_kind_by_type_id_impl(int64_t type_id);
int64_t native_reflect_type_element_id_impl(int64_t type_id);
int64_t native_reflect_type_key_id_impl(int64_t type_id);
int64_t native_reflect_type_value_id_impl(int64_t type_id);
int64_t native_reflect_type_parent_id_impl(int64_t type_id);
int64_t native_reflect_type_parent_count_impl(int64_t type_id);
int64_t native_reflect_type_parent_id_at_impl(int64_t type_id, int64_t index);
int64_t native_reflect_type_reachable_count_impl(int64_t type_id);
int64_t native_reflect_type_reachable_id_at_impl(int64_t type_id, int64_t index);
VjNativeString* native_reflect_type_documentation_impl(int64_t type_id);
int64_t native_reflect_type_source_start_offset_impl(int64_t type_id);
int64_t native_reflect_type_source_end_offset_impl(int64_t type_id);
int64_t native_reflect_field_count_impl(int64_t type_id);
VjNativeString* native_reflect_field_name_impl(int64_t type_id, int64_t index);
VjNativeString* native_reflect_field_documentation_impl(int64_t type_id, int64_t index);
int64_t native_reflect_field_default_kind_impl(int64_t type_id, int64_t index);
int64_t native_reflect_field_default_source_line_impl(int64_t type_id, int64_t index);
int64_t native_reflect_field_default_source_column_impl(int64_t type_id, int64_t index);
int64_t native_reflect_field_default_source_offset_impl(int64_t type_id, int64_t index);
int64_t native_reflect_field_default_source_end_offset_impl(int64_t type_id, int64_t index);
VjNativeString* native_reflect_method_documentation_impl(int64_t type_id, int64_t index);
int64_t native_reflect_field_type_id_impl(int64_t type_id, int64_t index);
int64_t native_reflect_field_visibility_impl(int64_t type_id, int64_t index);
int64_t native_reflect_method_count_impl(int64_t type_id);
VjNativeString* native_reflect_method_name_impl(int64_t type_id, int64_t index);
int64_t native_reflect_method_function_id_impl(int64_t type_id, int64_t index);
int64_t native_reflect_parameter_count_impl(int64_t type_id);
VjNativeString* native_reflect_parameter_name_impl(int64_t type_id, int64_t index);
int64_t native_reflect_parameter_constraint_type_id_impl(int64_t type_id, int64_t index);
int64_t native_reflect_parameter_default_type_id_impl(int64_t type_id, int64_t index);
int64_t native_reflect_argument_count_impl(int64_t type_id);
int64_t native_reflect_argument_type_id_impl(int64_t type_id, int64_t index);
int64_t native_reflect_variant_count_impl(int64_t type_id);
VjNativeString* native_reflect_variant_name_impl(int64_t type_id, int64_t index);
int64_t native_reflect_variant_payload_type_id_impl(int64_t type_id, int64_t index);
int64_t native_reflect_variant_payload_count_impl(int64_t type_id, int64_t index);
int64_t native_reflect_variant_payload_type_id_at_impl(int64_t type_id, int64_t index,
                                                        int64_t payload_index);
VjNativeString* native_reflect_function_name_impl(int64_t function_id);
int64_t native_reflect_function_return_type_id_impl(int64_t function_id);
int64_t native_reflect_function_flags_impl(int64_t function_id);
VjNativeString* native_reflect_function_source_file_impl(int64_t function_id);
int64_t native_reflect_function_source_start_offset_impl(int64_t function_id);
int64_t native_reflect_function_source_end_offset_impl(int64_t function_id);
VjNativeString* native_reflect_function_documentation_impl(int64_t function_id);
int64_t native_reflect_function_debug_line_count_impl(int64_t function_id);
int64_t native_reflect_function_debug_pc_impl(int64_t function_id, int64_t index);
int64_t native_reflect_function_debug_line_impl(int64_t function_id, int64_t index);
int64_t native_reflect_function_visibility_impl(int64_t function_id);
int64_t native_reflect_function_parameter_count_impl(int64_t function_id);
VjNativeString* native_reflect_function_parameter_name_impl(int64_t function_id, int64_t index);
int64_t native_reflect_function_parameter_type_id_impl(int64_t function_id, int64_t index);
int64_t native_reflect_function_parameter_flags_impl(int64_t function_id, int64_t index);
int64_t native_reflect_function_parameter_default_kind_impl(int64_t function_id, int64_t index);
int64_t native_reflect_function_parameter_default_source_line_impl(int64_t function_id, int64_t index);
int64_t native_reflect_function_parameter_default_source_column_impl(int64_t function_id, int64_t index);
int64_t native_reflect_function_parameter_default_source_offset_impl(int64_t function_id, int64_t index);
int64_t native_reflect_function_parameter_default_source_end_offset_impl(int64_t function_id, int64_t index);
int64_t native_reflect_function_artifact_id_impl(int64_t function_id);
int64_t native_reflect_function_artifact_identity_impl(int64_t function_id);
bool native_reflect_function_is_callable_impl(int64_t function_id);
int64_t native_reflect_function_call_count_impl(int64_t function_id);
int64_t native_reflect_function_total_time_ns_impl(int64_t function_id);
int64_t native_reflect_function_by_name_impl(const VjNativeString* name);
int64_t native_reflect_function_candidate_count_impl(const VjNativeString* name);
int64_t native_reflect_function_candidate_id_impl(const VjNativeString* name, int64_t index);
int64_t native_reflect_function_select_impl(const VjNativeString* name, int64_t values_bits);
int64_t native_reflect_function_debug_local_count_impl(int64_t function_id);
VjNativeString* native_reflect_function_debug_local_name_impl(int64_t function_id, int64_t index);
int64_t native_reflect_function_debug_local_type_index_impl(int64_t function_id, int64_t index);
int64_t native_reflect_function_debug_local_type_id_impl(int64_t function_id, int64_t index);
int64_t native_reflect_function_debug_local_slot_impl(int64_t function_id, int64_t index);
int64_t native_reflect_function_debug_local_start_pc_impl(int64_t function_id, int64_t index);
int64_t native_reflect_function_debug_local_end_pc_impl(int64_t function_id, int64_t index);
int64_t native_reflect_function_capture_count_impl(int64_t function_id);
VjNativeString* native_reflect_function_capture_name_impl(int64_t function_id, int64_t index);
int64_t native_reflect_function_capture_type_id_impl(int64_t function_id, int64_t index);
int64_t native_reflect_frame_count_impl(void);
int64_t native_reflect_frame_function_id_impl(int64_t depth);
VjNativeString* native_reflect_frame_name_impl(int64_t depth);
VjNativeString* native_reflect_frame_source_file_impl(int64_t depth);
int64_t native_reflect_frame_local_count_impl(int64_t depth);
VjNativeString* native_reflect_frame_local_name_impl(int64_t depth, int64_t index);
int64_t native_reflect_frame_local_value_impl(int64_t depth, int64_t index);
int64_t native_reflect_frame_capture_count_impl(int64_t depth);
VjNativeString* native_reflect_frame_capture_name_impl(int64_t depth, int64_t index);
int64_t native_reflect_frame_capture_value_impl(int64_t depth, int64_t index);
int64_t native_reflect_call0_impl(int64_t callable_bits);
int64_t native_reflect_call1_impl(int64_t callable_bits, int64_t arg_bits);
int64_t native_reflect_call_impl(int64_t callable_bits, int64_t values_bits);
int64_t native_reflect_method_call_impl(int64_t type_id, int64_t method_index,
                                        int64_t receiver_bits, int64_t values_bits);
int64_t native_reflect_call_by_name_impl(const VjNativeString* name, int64_t values_bits);
int64_t native_reflect_type_id_impl(int64_t value_bits);
VjNativeString* native_reflect_definition_module_public_impl(void);
int64_t native_reflect_type_id_authorized_impl(int64_t value_bits);
int64_t native_reflect_type_by_name_authorized_impl(const VjNativeString* name);
int64_t native_reflect_authorized_field_count_impl(int64_t type_id);
VjNativeString* native_reflect_type_name_impl(int64_t value_bits);
VjNativeString* native_reflect_kind_of_impl(int64_t value_bits);
VjNativeString* native_reflect_value_category_impl(int64_t value_bits);
bool native_reflect_is_impl(int64_t value_bits, int64_t type_id);
bool native_reflect_is_assignable_public_impl(int64_t value_bits, int64_t target_type_id);
int64_t native_reflect_module_by_name_impl(const VjNativeString* name);
int64_t native_reflect_module_of_type_impl(int64_t type_id);
VjNativeString* native_reflect_module_name_impl(int64_t module_id);
VjNativeString* native_reflect_module_path_impl(int64_t module_id);
VjNativeString* native_reflect_module_documentation_impl(int64_t module_id);
int64_t native_reflect_module_source_length_impl(int64_t module_id);
int64_t native_reflect_module_source_identity_impl(int64_t module_id);
VjNativeString* native_reflect_module_source_slice_impl(int64_t module_id, int64_t start, int64_t end);
int64_t native_reflect_module_artifact_id_impl(int64_t module_id);
int64_t native_reflect_module_artifact_identity_impl(int64_t module_id);
int64_t native_reflect_module_export_count_impl(int64_t module_id);
VjNativeString* native_reflect_module_export_name_impl(int64_t module_id, int64_t index);
VjNativeString* native_reflect_module_export_origin_module_impl(int64_t module_id, int64_t index);
VjNativeString* native_reflect_module_export_origin_name_impl(int64_t module_id, int64_t index);
int64_t native_reflect_module_export_kind_impl(int64_t module_id, int64_t index);
int64_t native_reflect_module_export_type_id_impl(int64_t module_id, int64_t index);
int64_t native_reflect_module_export_function_id_impl(int64_t module_id, int64_t index);
int64_t native_reflect_field_get_impl(int64_t type_id, int64_t index, int64_t receiver_bits);
int64_t native_reflect_authorized_field_get_impl(int64_t type_id, int64_t index,
                                                 int64_t receiver_bits);
int64_t native_reflect_field_set_impl(int64_t type_id, int64_t index, int64_t receiver_bits,
                                      int64_t value_bits);
int64_t native_reflect_authorized_field_set_impl(int64_t type_id, int64_t index,
                                                 int64_t receiver_bits, int64_t value_bits);
int64_t native_reflect_error_impl(const char* code, const char* message);
const char* native_reflect_definition_module_impl(void);
bool native_reflect_object_matches_impl(int64_t receiver_bits, uint32_t type_id,
                                         uint32_t field_index);
bool native_reflect_assignable_impl(int64_t value_bits, uint32_t type_id);
int64_t native_reflect_box_bool_impl(bool value);
int64_t native_reflect_construct_impl(int64_t type_id, int64_t values_bits);
const VjTypeInfo* native_reflect_type_info_impl(uint32_t type_id);
const VjTypeInfo* native_reflect_value_type_info_impl(int64_t value_bits);
bool native_reflect_construct_source_valid_impl(int64_t values_bits);
int64_t native_reflect_construct_new_object_impl(int64_t field_count, int64_t type_id);
void native_reflect_construct_set_field_name_impl(int64_t object, int64_t index, const char* name);
bool native_reflect_construct_source_field_impl(int64_t source_bits, const char* name,
                                                int64_t* out_value_bits);
bool native_reflect_construct_field_assignable_impl(int64_t value_bits, uint32_t type_id);
void native_reflect_construct_set_field_impl(int64_t object, int64_t index, int64_t value_bits);
int64_t native_reflect_construct_track_object_impl(int64_t object);

int64_t native_reflect_frame_count_runtime_impl(void);
int64_t native_reflect_frame_function_id_runtime_impl(int64_t depth);
const char* native_reflect_frame_name_runtime_impl(int64_t depth);
const char* native_reflect_frame_source_file_runtime_impl(int64_t depth);
int64_t native_reflect_frame_local_count_runtime_impl(int64_t depth);
const char* native_reflect_frame_local_name_runtime_impl(int64_t depth, int64_t index);
int64_t native_reflect_frame_local_value_runtime_impl(int64_t depth, int64_t index);
int64_t native_reflect_frame_capture_count_runtime_impl(int64_t depth);
const char* native_reflect_frame_capture_name_runtime_impl(int64_t depth, int64_t index);
int64_t native_reflect_frame_capture_value_runtime_impl(int64_t depth, int64_t index);
void* native_reflect_callable_target_runtime_impl(int64_t callable_bits);
const VjFunctionInfo* native_reflect_public_function_runtime_impl(void* callable);
int64_t native_reflect_prepare_call_runtime_impl(int64_t callable_bits,
                                                 const int64_t* input_args,
                                                 int64_t input_count,
                                                 int64_t** output_args,
                                                 int64_t* output_count,
                                                 const VjFunctionInfo* descriptor_override);
int64_t native_reflect_invoke_runtime_impl(void* callable, int64_t arg_count,
                                           const int64_t* args, bool* threw,
                                           int64_t* cause_bits);
int64_t native_reflect_invocation_error_runtime_impl(const char* message, int64_t cause_bits,
                                                     uint32_t function_id);
int64_t native_reflect_box_interface_result_runtime_impl(void* callable, int64_t result);
void* native_reflect_lookup_dispatch_symbol_runtime_impl(const char* name);
int64_t native_reflect_box_descriptor_result_runtime_impl(const VjFunctionInfo* function,
                                                          int64_t result);
const char* native_reflect_value_type_name_runtime_impl(int64_t value_bits);
const char* native_reflect_value_category_runtime_impl(int64_t value_bits);

}  // namespace vj::runtime

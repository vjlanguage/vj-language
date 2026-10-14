/** @file vj_native_reflect.cpp */
#include "vj/runtime/vj_native_reflect_impl.hpp"

#include "../utils/vj_alloc.hpp"
#include "runtime/vj_native_runtime.hpp"
#include "vj/runtime/vj_native_runtime_array_impl.hpp"
#include "vj/runtime/vj_native_runtime_value_impl.hpp"
#include "vj/runtime/vj_native_string_impl.hpp"
#include "vj/types.hpp"

#include <string>
#include <vector>

namespace vj::runtime {

void native_register_linked_introspection_metadata_impl(void);

}  // namespace vj::runtime

uint32_t vj_introspection_type_artifact_id(uint32_t type_id);
uint64_t vj_introspection_type_artifact_identity(uint32_t type_id);
const char* vj_introspection_type_name_by_id(uint32_t type_id);
const char* vj_introspection_kind_by_type_id(uint32_t type_id);
uint32_t vj_introspection_type_element_id(uint32_t type_id);
uint32_t vj_introspection_type_key_id(uint32_t type_id);
uint32_t vj_introspection_type_value_id(uint32_t type_id);
uint32_t vj_introspection_type_parent_id(uint32_t type_id);
size_t vj_introspection_type_parent_count(uint32_t type_id);
uint32_t vj_introspection_type_parent_id_at(uint32_t type_id, size_t index);
size_t vj_introspection_type_reachable_count(uint32_t type_id);
uint32_t vj_introspection_type_reachable_id_at(uint32_t type_id, size_t index);
const char* vj_introspection_type_documentation(uint32_t type_id);
uint32_t vj_introspection_type_source_start_offset(uint32_t type_id);
uint32_t vj_introspection_type_source_end_offset(uint32_t type_id);
size_t vj_introspection_field_count(uint32_t type_id);
const VjTypeFieldInfo* vj_introspection_field(uint32_t type_id, size_t index);
const char* vj_introspection_field_documentation(uint32_t type_id, size_t index);
VjFieldDefaultKind vj_introspection_field_default_kind(uint32_t type_id, size_t index);
uint32_t vj_introspection_field_default_source_line(uint32_t type_id, size_t index);
uint32_t vj_introspection_field_default_source_column(uint32_t type_id, size_t index);
uint32_t vj_introspection_field_default_source_offset(uint32_t type_id, size_t index);
uint32_t vj_introspection_field_default_source_end_offset(uint32_t type_id, size_t index);
const char* vj_introspection_method_documentation(uint32_t type_id, size_t index);
VjMetadataVisibility vj_introspection_field_visibility(uint32_t type_id, size_t index);
size_t vj_introspection_method_count(uint32_t type_id);
const VjTypeMethodInfo* vj_introspection_method(uint32_t type_id, size_t index);
const VjFunctionInfo* vj_introspection_function(uint32_t function_id);
uint32_t vj_introspection_type_id_by_name_authorized(const char* name,
                                                     const char* module_name);
size_t vj_introspection_authorized_field_count(uint32_t type_id, const char* module_name);
const VjTypeInfo* vj_introspection_type_by_id_authorized(uint32_t type_id,
                                                          const char* module_name);
size_t vj_introspection_parameter_count(uint32_t type_id);
const VjTypeParameterInfo* vj_introspection_parameter(uint32_t type_id, size_t index);
uint32_t vj_introspection_parameter_constraint_type_id(uint32_t type_id, size_t index);
uint32_t vj_introspection_parameter_default_type_id(uint32_t type_id, size_t index);
size_t vj_introspection_argument_count(uint32_t type_id);
uint32_t vj_introspection_argument_type_id(uint32_t type_id, size_t index);
size_t vj_introspection_variant_count(uint32_t type_id);
const VjTypeVariantInfo* vj_introspection_variant(uint32_t type_id, size_t index);
uint32_t vj_introspection_variant_payload_type_id(uint32_t type_id, size_t index);
size_t vj_introspection_variant_payload_count(uint32_t type_id, size_t index);
uint32_t vj_introspection_variant_payload_type_id_at(uint32_t type_id, size_t variant_index,
                                                     size_t payload_index);
const char* vj_introspection_function_name(uint32_t function_id);
uint32_t vj_introspection_function_return_type_id(uint32_t function_id);
uint32_t vj_introspection_function_flags(uint32_t function_id);
const char* vj_introspection_function_source_file(uint32_t function_id);
uint32_t vj_introspection_function_source_start_offset(uint32_t function_id);
uint32_t vj_introspection_function_source_end_offset(uint32_t function_id);
const char* vj_introspection_function_documentation(uint32_t function_id);
size_t vj_introspection_function_debug_line_count(uint32_t function_id);
const VjFunctionDebugLineInfo* vj_introspection_function_debug_line(uint32_t function_id,
                                                                    size_t index);
VjMetadataVisibility vj_introspection_function_visibility(uint32_t function_id);
size_t vj_introspection_function_parameter_count(uint32_t function_id);
const VjFunctionParameterInfo* vj_introspection_function_parameter(uint32_t function_id,
                                                                    size_t index);
uint32_t vj_introspection_function_parameter_default_kind(uint32_t function_id, size_t index);
uint32_t vj_introspection_function_parameter_default_source_line(uint32_t function_id, size_t index);
uint32_t vj_introspection_function_parameter_default_source_column(uint32_t function_id, size_t index);
uint32_t vj_introspection_function_parameter_default_source_offset(uint32_t function_id, size_t index);
uint32_t vj_introspection_function_parameter_default_source_end_offset(uint32_t function_id, size_t index);
uint32_t vj_introspection_function_artifact_id(uint32_t function_id);
uint64_t vj_introspection_function_artifact_identity(uint32_t function_id);
bool vj_introspection_function_is_callable(uint32_t function_id);
uint64_t vj_introspection_function_call_count(uint32_t function_id);
uint64_t vj_introspection_function_total_time_ns(uint32_t function_id);
uint32_t vj_introspection_function_by_name(const char* name);
size_t vj_introspection_function_candidate_count(const char* name);
uint32_t vj_introspection_function_candidate_id(const char* name, size_t index);
VjFunctionSelectionStatus vj_introspection_function_select(const char* name,
                                                           const uint32_t* argument_type_ids,
                                                           size_t argument_count,
                                                           uint32_t* out_function_id);
size_t vj_introspection_function_debug_local_count(uint32_t function_id);
const VjFunctionDebugLocalInfo* vj_introspection_function_debug_local(uint32_t function_id,
                                                                      size_t index);
size_t vj_introspection_function_capture_count(uint32_t function_id);
const VjFunctionCaptureInfo* vj_introspection_function_capture(uint32_t function_id,
                                                                size_t index);
uint32_t vj_introspection_module_by_name(const char* name);
uint32_t vj_introspection_module_of_type(uint32_t type_id);
const VjModuleInfo* vj_introspection_module(uint32_t module_id);
const char* vj_introspection_module_path(uint32_t module_id);
const char* vj_introspection_module_documentation(uint32_t module_id);
size_t vj_introspection_module_source_length(uint32_t module_id);
uint64_t vj_introspection_module_source_identity(uint32_t module_id);
bool vj_introspection_module_source_slice(uint32_t module_id, size_t start, size_t end,
                                          const uint8_t** data, size_t* length);
uint32_t vj_introspection_module_artifact_id(uint32_t module_id);
uint64_t vj_introspection_module_artifact_identity(uint32_t module_id);
size_t vj_introspection_module_export_count(uint32_t module_id);
const VjModuleExportInfo* vj_introspection_module_export(uint32_t module_id, size_t index);
const char* vj_introspection_module_export_origin_module(uint32_t module_id, size_t index);
const char* vj_introspection_module_export_origin_name(uint32_t module_id, size_t index);
const VjTypeFieldInfo* vj_introspection_authorized_field(uint32_t type_id, size_t index,
                                                         const char* module_name);

namespace vj::runtime {

int64_t native_reflect_type_by_name_impl(const VjNativeString* name) {
    if (!name || name->length < 0) return 0;
    native_register_linked_introspection_metadata_impl();
    if (!vj_types_init()) return 0;
    std::string requested(name->chars, static_cast<size_t>(name->length));
    const VjTypeInfo* type = vj_type_find_public(requested.c_str());
    return type ? static_cast<int64_t>(type->id) : 0;
}

int64_t native_reflect_type_artifact_id_impl(int64_t type_id) {
    native_register_linked_introspection_metadata_impl();
    return type_id > 0 ? static_cast<int64_t>(vj_introspection_type_artifact_id(
        static_cast<uint32_t>(type_id))) : 0;
}

int64_t native_reflect_type_artifact_identity_impl(int64_t type_id) {
    native_register_linked_introspection_metadata_impl();
    return type_id > 0 ? static_cast<int64_t>(vj_introspection_type_artifact_identity(
        static_cast<uint32_t>(type_id))) : 0;
}

VjNativeString* native_reflect_type_name_by_id_impl(int64_t type_id) {
    native_register_linked_introspection_metadata_impl();
    if (type_id <= 0) return native_make_string_cstr_impl("");
    const char* name = vj_introspection_type_name_by_id(static_cast<uint32_t>(type_id));
    return native_make_string_cstr_impl(name ? name : "");
}

VjNativeString* native_reflect_kind_by_type_id_impl(int64_t type_id) {
    native_register_linked_introspection_metadata_impl();
    if (type_id <= 0) return native_make_string_cstr_impl("unknown");
    const char* kind = vj_introspection_kind_by_type_id(static_cast<uint32_t>(type_id));
    return native_make_string_cstr_impl(kind ? kind : "unknown");
}

int64_t native_reflect_type_element_id_impl(int64_t type_id) {
    native_register_linked_introspection_metadata_impl();
    return type_id > 0 ? static_cast<int64_t>(vj_introspection_type_element_id(
        static_cast<uint32_t>(type_id))) : 0;
}

int64_t native_reflect_type_key_id_impl(int64_t type_id) {
    native_register_linked_introspection_metadata_impl();
    return type_id > 0 ? static_cast<int64_t>(vj_introspection_type_key_id(
        static_cast<uint32_t>(type_id))) : 0;
}

int64_t native_reflect_type_value_id_impl(int64_t type_id) {
    native_register_linked_introspection_metadata_impl();
    return type_id > 0 ? static_cast<int64_t>(vj_introspection_type_value_id(
        static_cast<uint32_t>(type_id))) : 0;
}

int64_t native_reflect_type_parent_id_impl(int64_t type_id) {
    native_register_linked_introspection_metadata_impl();
    return type_id > 0 ? static_cast<int64_t>(vj_introspection_type_parent_id(
        static_cast<uint32_t>(type_id))) : 0;
}

int64_t native_reflect_type_parent_count_impl(int64_t type_id) {
    native_register_linked_introspection_metadata_impl();
    return type_id > 0 ? static_cast<int64_t>(vj_introspection_type_parent_count(
        static_cast<uint32_t>(type_id))) : 0;
}

int64_t native_reflect_type_parent_id_at_impl(int64_t type_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    return type_id > 0 && index >= 0 ? static_cast<int64_t>(vj_introspection_type_parent_id_at(
        static_cast<uint32_t>(type_id), static_cast<size_t>(index))) : 0;
}

int64_t native_reflect_type_reachable_count_impl(int64_t type_id) {
    native_register_linked_introspection_metadata_impl();
    return type_id > 0 ? static_cast<int64_t>(vj_introspection_type_reachable_count(
        static_cast<uint32_t>(type_id))) : 0;
}

int64_t native_reflect_type_reachable_id_at_impl(int64_t type_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    return type_id > 0 && index >= 0 ? static_cast<int64_t>(
        vj_introspection_type_reachable_id_at(static_cast<uint32_t>(type_id),
                                              static_cast<size_t>(index))) : 0;
}

VjNativeString* native_reflect_type_documentation_impl(int64_t type_id) {
    native_register_linked_introspection_metadata_impl();
    if (type_id <= 0) return native_make_string_cstr_impl("");
    const char* documentation = vj_introspection_type_documentation(
        static_cast<uint32_t>(type_id));
    return native_make_string_cstr_impl(documentation ? documentation : "");
}

int64_t native_reflect_type_source_start_offset_impl(int64_t type_id) {
    native_register_linked_introspection_metadata_impl();
    return type_id > 0 ? static_cast<int64_t>(vj_introspection_type_source_start_offset(
        static_cast<uint32_t>(type_id))) : 0;
}

int64_t native_reflect_type_source_end_offset_impl(int64_t type_id) {
    native_register_linked_introspection_metadata_impl();
    return type_id > 0 ? static_cast<int64_t>(vj_introspection_type_source_end_offset(
        static_cast<uint32_t>(type_id))) : 0;
}

int64_t native_reflect_field_count_impl(int64_t type_id) {
    native_register_linked_introspection_metadata_impl();
    return type_id > 0 ? static_cast<int64_t>(vj_introspection_field_count(
        static_cast<uint32_t>(type_id))) : 0;
}

VjNativeString* native_reflect_field_name_impl(int64_t type_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (type_id <= 0 || index < 0) return native_make_string_cstr_impl("");
    const VjTypeFieldInfo* field = vj_introspection_field(
        static_cast<uint32_t>(type_id), static_cast<size_t>(index));
    return native_make_string_cstr_impl(field && field->name ? field->name : "");
}

VjNativeString* native_reflect_field_documentation_impl(int64_t type_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (type_id <= 0 || index < 0) return native_make_string_cstr_impl("");
    const char* documentation = vj_introspection_field_documentation(
        static_cast<uint32_t>(type_id), static_cast<size_t>(index));
    return native_make_string_cstr_impl(documentation ? documentation : "");
}

int64_t native_reflect_field_default_kind_impl(int64_t type_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (type_id <= 0 || index < 0) return VJ_FIELD_DEFAULT_NONE;
    return static_cast<int64_t>(vj_introspection_field_default_kind(
        static_cast<uint32_t>(type_id), static_cast<size_t>(index)));
}

int64_t native_reflect_field_default_source_line_impl(int64_t type_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (type_id <= 0 || index < 0) return 0;
    return static_cast<int64_t>(vj_introspection_field_default_source_line(
        static_cast<uint32_t>(type_id), static_cast<size_t>(index)));
}

int64_t native_reflect_field_default_source_column_impl(int64_t type_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (type_id <= 0 || index < 0) return 0;
    return static_cast<int64_t>(vj_introspection_field_default_source_column(
        static_cast<uint32_t>(type_id), static_cast<size_t>(index)));
}

int64_t native_reflect_field_default_source_offset_impl(int64_t type_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (type_id <= 0 || index < 0) return 0;
    return static_cast<int64_t>(vj_introspection_field_default_source_offset(
        static_cast<uint32_t>(type_id), static_cast<size_t>(index)));
}

int64_t native_reflect_field_default_source_end_offset_impl(int64_t type_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (type_id <= 0 || index < 0) return 0;
    return static_cast<int64_t>(vj_introspection_field_default_source_end_offset(
        static_cast<uint32_t>(type_id), static_cast<size_t>(index)));
}

VjNativeString* native_reflect_method_documentation_impl(int64_t type_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (type_id <= 0 || index < 0) return native_make_string_cstr_impl("");
    const char* documentation = vj_introspection_method_documentation(
        static_cast<uint32_t>(type_id), static_cast<size_t>(index));
    return native_make_string_cstr_impl(documentation ? documentation : "");
}

int64_t native_reflect_field_type_id_impl(int64_t type_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (type_id <= 0 || index < 0) return 0;
    const VjTypeFieldInfo* field = vj_introspection_field(
        static_cast<uint32_t>(type_id), static_cast<size_t>(index));
    return field ? static_cast<int64_t>(field->type_id) : 0;
}

int64_t native_reflect_field_visibility_impl(int64_t type_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (type_id <= 0 || index < 0) return static_cast<int64_t>(VJ_METADATA_PRIVATE);
    return static_cast<int64_t>(vj_introspection_field_visibility(
        static_cast<uint32_t>(type_id), static_cast<size_t>(index)));
}

int64_t native_reflect_method_count_impl(int64_t type_id) {
    native_register_linked_introspection_metadata_impl();
    return type_id > 0 ? static_cast<int64_t>(vj_introspection_method_count(
        static_cast<uint32_t>(type_id))) : 0;
}

VjNativeString* native_reflect_method_name_impl(int64_t type_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (type_id <= 0 || index < 0) return native_make_string_cstr_impl("");
    const VjTypeMethodInfo* method = vj_introspection_method(
        static_cast<uint32_t>(type_id), static_cast<size_t>(index));
    return native_make_string_cstr_impl(method && method->name ? method->name : "");
}

int64_t native_reflect_method_function_id_impl(int64_t type_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (type_id <= 0 || index < 0) return 0;
    const VjTypeMethodInfo* method = vj_introspection_method(
        static_cast<uint32_t>(type_id), static_cast<size_t>(index));
    return method ? static_cast<int64_t>(method->function_id) : 0;
}

int64_t native_reflect_parameter_count_impl(int64_t type_id) {
    native_register_linked_introspection_metadata_impl();
    return type_id > 0 ? static_cast<int64_t>(vj_introspection_parameter_count(
        static_cast<uint32_t>(type_id))) : 0;
}

VjNativeString* native_reflect_parameter_name_impl(int64_t type_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (type_id <= 0 || index < 0) return native_make_string_cstr_impl("");
    const VjTypeParameterInfo* parameter = vj_introspection_parameter(
        static_cast<uint32_t>(type_id), static_cast<size_t>(index));
    return native_make_string_cstr_impl(parameter && parameter->name ? parameter->name : "");
}

int64_t native_reflect_parameter_constraint_type_id_impl(int64_t type_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    return type_id > 0 && index >= 0 ? static_cast<int64_t>(
        vj_introspection_parameter_constraint_type_id(static_cast<uint32_t>(type_id),
                                                      static_cast<size_t>(index))) : 0;
}

int64_t native_reflect_parameter_default_type_id_impl(int64_t type_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    return type_id > 0 && index >= 0 ? static_cast<int64_t>(
        vj_introspection_parameter_default_type_id(static_cast<uint32_t>(type_id),
                                                   static_cast<size_t>(index))) : 0;
}

int64_t native_reflect_argument_count_impl(int64_t type_id) {
    native_register_linked_introspection_metadata_impl();
    return type_id > 0 ? static_cast<int64_t>(vj_introspection_argument_count(
        static_cast<uint32_t>(type_id))) : 0;
}

int64_t native_reflect_argument_type_id_impl(int64_t type_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    return type_id > 0 && index >= 0 ? static_cast<int64_t>(
        vj_introspection_argument_type_id(static_cast<uint32_t>(type_id),
                                           static_cast<size_t>(index))) : 0;
}

int64_t native_reflect_variant_count_impl(int64_t type_id) {
    native_register_linked_introspection_metadata_impl();
    return type_id > 0 ? static_cast<int64_t>(vj_introspection_variant_count(
        static_cast<uint32_t>(type_id))) : 0;
}

VjNativeString* native_reflect_variant_name_impl(int64_t type_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (type_id <= 0 || index < 0) return native_make_string_cstr_impl("");
    const VjTypeVariantInfo* variant = vj_introspection_variant(
        static_cast<uint32_t>(type_id), static_cast<size_t>(index));
    return native_make_string_cstr_impl(variant && variant->name ? variant->name : "");
}

int64_t native_reflect_variant_payload_type_id_impl(int64_t type_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    return type_id > 0 && index >= 0 ? static_cast<int64_t>(
        vj_introspection_variant_payload_type_id(static_cast<uint32_t>(type_id),
                                                  static_cast<size_t>(index))) : 0;
}

int64_t native_reflect_variant_payload_count_impl(int64_t type_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    return type_id > 0 && index >= 0 ? static_cast<int64_t>(
        vj_introspection_variant_payload_count(static_cast<uint32_t>(type_id),
                                               static_cast<size_t>(index))) : 0;
}

int64_t native_reflect_variant_payload_type_id_at_impl(int64_t type_id, int64_t index,
                                                        int64_t payload_index) {
    native_register_linked_introspection_metadata_impl();
    return type_id > 0 && index >= 0 && payload_index >= 0 ? static_cast<int64_t>(
        vj_introspection_variant_payload_type_id_at(static_cast<uint32_t>(type_id),
                                                    static_cast<size_t>(index),
                                                    static_cast<size_t>(payload_index))) : 0;
}

VjNativeString* native_reflect_function_name_impl(int64_t function_id) {
    native_register_linked_introspection_metadata_impl();
    if (function_id <= 0) return native_make_string_cstr_impl("");
    return native_make_string_cstr_impl(vj_introspection_function_name(
        static_cast<uint32_t>(function_id)));
}

int64_t native_reflect_function_return_type_id_impl(int64_t function_id) {
    native_register_linked_introspection_metadata_impl();
    if (function_id <= 0) return 0;
    return static_cast<int64_t>(vj_introspection_function_return_type_id(
        static_cast<uint32_t>(function_id)));
}

int64_t native_reflect_function_flags_impl(int64_t function_id) {
    native_register_linked_introspection_metadata_impl();
    if (function_id <= 0) return 0;
    return static_cast<int64_t>(vj_introspection_function_flags(
        static_cast<uint32_t>(function_id)));
}

VjNativeString* native_reflect_function_source_file_impl(int64_t function_id) {
    native_register_linked_introspection_metadata_impl();
    if (function_id <= 0) return native_make_string_cstr_impl("");
    const char* source = vj_introspection_function_source_file(
        static_cast<uint32_t>(function_id));
    return native_make_string_cstr_impl(source ? source : "");
}

int64_t native_reflect_function_source_start_offset_impl(int64_t function_id) {
    native_register_linked_introspection_metadata_impl();
    return function_id > 0 ? static_cast<int64_t>(vj_introspection_function_source_start_offset(
        static_cast<uint32_t>(function_id))) : 0;
}

int64_t native_reflect_function_source_end_offset_impl(int64_t function_id) {
    native_register_linked_introspection_metadata_impl();
    return function_id > 0 ? static_cast<int64_t>(vj_introspection_function_source_end_offset(
        static_cast<uint32_t>(function_id))) : 0;
}

VjNativeString* native_reflect_function_documentation_impl(int64_t function_id) {
    native_register_linked_introspection_metadata_impl();
    if (function_id <= 0) return native_make_string_cstr_impl("");
    const char* documentation = vj_introspection_function_documentation(
        static_cast<uint32_t>(function_id));
    return native_make_string_cstr_impl(documentation ? documentation : "");
}

int64_t native_reflect_function_debug_line_count_impl(int64_t function_id) {
    native_register_linked_introspection_metadata_impl();
    if (function_id <= 0) return 0;
    return static_cast<int64_t>(vj_introspection_function_debug_line_count(
        static_cast<uint32_t>(function_id)));
}

int64_t native_reflect_function_debug_pc_impl(int64_t function_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (function_id <= 0 || index < 0) return 0;
    const VjFunctionDebugLineInfo* line = vj_introspection_function_debug_line(
        static_cast<uint32_t>(function_id), static_cast<size_t>(index));
    return line ? static_cast<int64_t>(line->pc) : 0;
}

int64_t native_reflect_function_debug_line_impl(int64_t function_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (function_id <= 0 || index < 0) return 0;
    const VjFunctionDebugLineInfo* line = vj_introspection_function_debug_line(
        static_cast<uint32_t>(function_id), static_cast<size_t>(index));
    return line ? static_cast<int64_t>(line->line) : 0;
}

int64_t native_reflect_function_visibility_impl(int64_t function_id) {
    native_register_linked_introspection_metadata_impl();
    return function_id > 0 ? static_cast<int64_t>(vj_introspection_function_visibility(
        static_cast<uint32_t>(function_id))) : static_cast<int64_t>(VJ_METADATA_PRIVATE);
}

int64_t native_reflect_function_parameter_count_impl(int64_t function_id) {
    native_register_linked_introspection_metadata_impl();
    return function_id > 0 ? static_cast<int64_t>(vj_introspection_function_parameter_count(
        static_cast<uint32_t>(function_id))) : 0;
}

VjNativeString* native_reflect_function_parameter_name_impl(int64_t function_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (function_id <= 0 || index < 0) return native_make_string_cstr_impl("");
    const VjFunctionParameterInfo* parameter = vj_introspection_function_parameter(
        static_cast<uint32_t>(function_id), static_cast<size_t>(index));
    return native_make_string_cstr_impl(parameter && parameter->name ? parameter->name : "");
}

int64_t native_reflect_function_parameter_type_id_impl(int64_t function_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (function_id <= 0 || index < 0) return 0;
    const VjFunctionParameterInfo* parameter = vj_introspection_function_parameter(
        static_cast<uint32_t>(function_id), static_cast<size_t>(index));
    return parameter ? static_cast<int64_t>(parameter->type_id) : 0;
}

int64_t native_reflect_function_parameter_flags_impl(int64_t function_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (function_id <= 0 || index < 0) return 0;
    const VjFunctionParameterInfo* parameter = vj_introspection_function_parameter(
        static_cast<uint32_t>(function_id), static_cast<size_t>(index));
    return parameter ? static_cast<int64_t>(parameter->flags) : 0;
}

int64_t native_reflect_function_parameter_default_kind_impl(int64_t function_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (function_id <= 0 || index < 0) return static_cast<int64_t>(VJ_FUNCTION_DEFAULT_NONE);
    return static_cast<int64_t>(vj_introspection_function_parameter_default_kind(
        static_cast<uint32_t>(function_id), static_cast<size_t>(index)));
}

int64_t native_reflect_function_parameter_default_source_line_impl(int64_t function_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (function_id <= 0 || index < 0) return 0;
    return static_cast<int64_t>(vj_introspection_function_parameter_default_source_line(
        static_cast<uint32_t>(function_id), static_cast<size_t>(index)));
}

int64_t native_reflect_function_parameter_default_source_column_impl(int64_t function_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (function_id <= 0 || index < 0) return 0;
    return static_cast<int64_t>(vj_introspection_function_parameter_default_source_column(
        static_cast<uint32_t>(function_id), static_cast<size_t>(index)));
}

int64_t native_reflect_function_parameter_default_source_offset_impl(int64_t function_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (function_id <= 0 || index < 0) return 0;
    return static_cast<int64_t>(vj_introspection_function_parameter_default_source_offset(
        static_cast<uint32_t>(function_id), static_cast<size_t>(index)));
}

int64_t native_reflect_function_parameter_default_source_end_offset_impl(int64_t function_id,
                                                                          int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (function_id <= 0 || index < 0) return 0;
    return static_cast<int64_t>(vj_introspection_function_parameter_default_source_end_offset(
        static_cast<uint32_t>(function_id), static_cast<size_t>(index)));
}

int64_t native_reflect_function_artifact_id_impl(int64_t function_id) {
    native_register_linked_introspection_metadata_impl();
    return function_id > 0 ? static_cast<int64_t>(vj_introspection_function_artifact_id(
        static_cast<uint32_t>(function_id))) : 0;
}

int64_t native_reflect_function_artifact_identity_impl(int64_t function_id) {
    native_register_linked_introspection_metadata_impl();
    return function_id > 0 ? static_cast<int64_t>(vj_introspection_function_artifact_identity(
        static_cast<uint32_t>(function_id))) : 0;
}

bool native_reflect_function_is_callable_impl(int64_t function_id) {
    native_register_linked_introspection_metadata_impl();
    return function_id > 0 && vj_introspection_function_is_callable(
        static_cast<uint32_t>(function_id));
}

int64_t native_reflect_function_call_count_impl(int64_t function_id) {
    native_register_linked_introspection_metadata_impl();
    return function_id > 0 ? static_cast<int64_t>(vj_introspection_function_call_count(
        static_cast<uint32_t>(function_id))) : 0;
}

int64_t native_reflect_function_total_time_ns_impl(int64_t function_id) {
    native_register_linked_introspection_metadata_impl();
    return function_id > 0 ? static_cast<int64_t>(vj_introspection_function_total_time_ns(
        static_cast<uint32_t>(function_id))) : 0;
}

int64_t native_reflect_function_by_name_impl(const VjNativeString* name) {
    native_register_linked_introspection_metadata_impl();
    if (!name) return 0;
    return static_cast<int64_t>(vj_introspection_function_by_name(name->chars));
}

int64_t native_reflect_function_candidate_count_impl(const VjNativeString* name) {
    native_register_linked_introspection_metadata_impl();
    if (!name) return 0;
    return static_cast<int64_t>(vj_introspection_function_candidate_count(name->chars));
}

int64_t native_reflect_function_candidate_id_impl(const VjNativeString* name, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (!name || index < 0) return 0;
    return static_cast<int64_t>(vj_introspection_function_candidate_id(
        name->chars, static_cast<size_t>(index)));
}

int64_t native_reflect_function_select_impl(const VjNativeString* name, int64_t values_bits) {
    native_register_linked_introspection_metadata_impl();
    if (!name) {
        return native_reflect_error_impl("invalidArguments",
                                         "functionSelect requires a name and argument array");
    }
    if (!native_array_is_handle_impl(values_bits)) {
        return native_reflect_error_impl("invalidArguments",
                                         "functionSelect requires an argument array");
    }
    int64_t const count = native_array_len_impl(values_bits);
    if (count < 0) {
        return native_reflect_error_impl("invalidArguments",
                                         "functionSelect requires an argument array");
    }
    std::vector<uint32_t> argument_type_ids;
    argument_type_ids.reserve(static_cast<size_t>(count));
    for (int64_t index = 0; index < count; ++index) {
        int64_t const value_bits = native_array_get_at_impl(values_bits, index);
        const VjTypeInfo* type = native_reflect_value_type_info_impl(value_bits);
        if (!type) {
            return native_reflect_error_impl("argumentTypeMismatch",
                                             "argument has no canonical runtime type");
        }
        argument_type_ids.push_back(type->id);
    }
    uint32_t function_id = 0;
    VjFunctionSelectionStatus const status = vj_introspection_function_select(
        name->chars, argument_type_ids.data(), argument_type_ids.size(), &function_id);
    if (status == VJ_FUNCTION_SELECTION_SELECTED) {
        return native_box_int_value_impl(static_cast<int64_t>(function_id));
    }
    if (status == VJ_FUNCTION_SELECTION_AMBIGUOUS) {
        return native_reflect_error_impl("ambiguousOverload",
                                         "multiple reflected candidates have the same best match");
    }
    if (status == VJ_FUNCTION_SELECTION_INVALID_ARGUMENTS) {
        return native_reflect_error_impl("invalidArguments",
                                         "functionSelect received invalid argument metadata");
    }
    return native_reflect_error_impl("noMatchingOverload",
                                     "no reflected candidate accepts the supplied argument types");
}

namespace {
const VjFunctionDebugLocalInfo* native_reflect_debug_local_impl(int64_t function_id,
                                                                 int64_t index) {
    if (function_id <= 0 || index < 0) return nullptr;
    return vj_introspection_function_debug_local(static_cast<uint32_t>(function_id),
                                                 static_cast<size_t>(index));
}
}

int64_t native_reflect_function_debug_local_count_impl(int64_t function_id) {
    native_register_linked_introspection_metadata_impl();
    return function_id > 0 ? static_cast<int64_t>(vj_introspection_function_debug_local_count(
        static_cast<uint32_t>(function_id))) : 0;
}

VjNativeString* native_reflect_function_debug_local_name_impl(int64_t function_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    const VjFunctionDebugLocalInfo* local = native_reflect_debug_local_impl(function_id, index);
    return native_make_string_cstr_impl(local && local->name ? local->name : "");
}

int64_t native_reflect_function_debug_local_type_index_impl(int64_t function_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    const VjFunctionDebugLocalInfo* local = native_reflect_debug_local_impl(function_id, index);
    return local ? static_cast<int64_t>(local->type_index) : 0;
}

int64_t native_reflect_function_debug_local_type_id_impl(int64_t function_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    const VjFunctionDebugLocalInfo* local = native_reflect_debug_local_impl(function_id, index);
    return local ? static_cast<int64_t>(local->type_id) : 0;
}

int64_t native_reflect_function_debug_local_slot_impl(int64_t function_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    const VjFunctionDebugLocalInfo* local = native_reflect_debug_local_impl(function_id, index);
    return local ? static_cast<int64_t>(local->slot) : 0;
}

int64_t native_reflect_function_debug_local_start_pc_impl(int64_t function_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    const VjFunctionDebugLocalInfo* local = native_reflect_debug_local_impl(function_id, index);
    return local ? static_cast<int64_t>(local->start_pc) : 0;
}

int64_t native_reflect_function_debug_local_end_pc_impl(int64_t function_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    const VjFunctionDebugLocalInfo* local = native_reflect_debug_local_impl(function_id, index);
    return local ? static_cast<int64_t>(local->end_pc) : 0;
}

int64_t native_reflect_function_capture_count_impl(int64_t function_id) {
    native_register_linked_introspection_metadata_impl();
    return function_id > 0 ? static_cast<int64_t>(vj_introspection_function_capture_count(
        static_cast<uint32_t>(function_id))) : 0;
}

VjNativeString* native_reflect_function_capture_name_impl(int64_t function_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (function_id <= 0 || index < 0) return native_make_string_cstr_impl("");
    const VjFunctionCaptureInfo* capture = vj_introspection_function_capture(
        static_cast<uint32_t>(function_id), static_cast<size_t>(index));
    return native_make_string_cstr_impl(capture && capture->name ? capture->name : "");
}

int64_t native_reflect_function_capture_type_id_impl(int64_t function_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (function_id <= 0 || index < 0) return 0;
    const VjFunctionCaptureInfo* capture = vj_introspection_function_capture(
        static_cast<uint32_t>(function_id), static_cast<size_t>(index));
    return capture ? static_cast<int64_t>(capture->type_id) : 0;
}

int64_t native_reflect_frame_count_impl(void) {
    return native_reflect_frame_count_runtime_impl();
}

int64_t native_reflect_frame_function_id_impl(int64_t depth) {
    return native_reflect_frame_function_id_runtime_impl(depth);
}

VjNativeString* native_reflect_frame_name_impl(int64_t depth) {
    return native_make_string_cstr_impl(native_reflect_frame_name_runtime_impl(depth));
}

VjNativeString* native_reflect_frame_source_file_impl(int64_t depth) {
    return native_make_string_cstr_impl(native_reflect_frame_source_file_runtime_impl(depth));
}

int64_t native_reflect_frame_local_count_impl(int64_t depth) {
    return native_reflect_frame_local_count_runtime_impl(depth);
}

VjNativeString* native_reflect_frame_local_name_impl(int64_t depth, int64_t index) {
    return native_make_string_cstr_impl(
        native_reflect_frame_local_name_runtime_impl(depth, index));
}

int64_t native_reflect_frame_local_value_impl(int64_t depth, int64_t index) {
    return native_reflect_frame_local_value_runtime_impl(depth, index);
}

int64_t native_reflect_frame_capture_count_impl(int64_t depth) {
    return native_reflect_frame_capture_count_runtime_impl(depth);
}

VjNativeString* native_reflect_frame_capture_name_impl(int64_t depth, int64_t index) {
    return native_make_string_cstr_impl(
        native_reflect_frame_capture_name_runtime_impl(depth, index));
}

int64_t native_reflect_frame_capture_value_impl(int64_t depth, int64_t index) {
    return native_reflect_frame_capture_value_runtime_impl(depth, index);
}

int64_t native_reflect_call0_impl(int64_t callable_bits) {
    native_register_linked_introspection_metadata_impl();
    int64_t* args = nullptr;
    int64_t arg_count = 0;
    int64_t const validation = native_reflect_prepare_call_runtime_impl(
        callable_bits, nullptr, 0, &args, &arg_count, nullptr);
    if (validation != 0) return validation;
    void* callable = native_reflect_callable_target_runtime_impl(callable_bits);
    const VjFunctionInfo* function = native_reflect_public_function_runtime_impl(callable);
    bool threw = false;
    int64_t cause = 0;
    int64_t const result = native_reflect_invoke_runtime_impl(
        callable, arg_count, args, &threw, &cause);
    vj_heap_free(args);
    if (threw) {
        return native_reflect_invocation_error_runtime_impl(
            "reflected invocation failed", cause, function ? function->id : 0);
    }
    return native_reflect_box_interface_result_runtime_impl(callable, result);
}

int64_t native_reflect_call1_impl(int64_t callable_bits, int64_t arg_bits) {
    native_register_linked_introspection_metadata_impl();
    int64_t* args = nullptr;
    int64_t arg_count = 0;
    int64_t const validation = native_reflect_prepare_call_runtime_impl(
        callable_bits, &arg_bits, 1, &args, &arg_count, nullptr);
    if (validation != 0) return validation;
    void* callable = native_reflect_callable_target_runtime_impl(callable_bits);
    const VjFunctionInfo* function = native_reflect_public_function_runtime_impl(callable);
    bool threw = false;
    int64_t cause = 0;
    int64_t const result = native_reflect_invoke_runtime_impl(
        callable, arg_count, args, &threw, &cause);
    vj_heap_free(args);
    if (threw) {
        return native_reflect_invocation_error_runtime_impl(
            "reflected invocation failed", cause, function ? function->id : 0);
    }
    return native_reflect_box_interface_result_runtime_impl(callable, result);
}

int64_t native_reflect_call_impl(int64_t callable_bits, int64_t values_bits) {
    native_register_linked_introspection_metadata_impl();
    if (!native_array_is_handle_impl(values_bits)) {
        return native_reflect_error_impl("invalidArguments", "call requires an argument array");
    }
    int64_t const count = native_array_len_impl(values_bits);
    if (count < 0) {
        return native_reflect_error_impl("invalidArguments", "call requires an argument array");
    }
    int64_t* packed = count > 0
                          ? static_cast<int64_t*>(vj_heap_alloc(
                                static_cast<size_t>(count) * sizeof(int64_t)))
                          : nullptr;
    if (count > 0 && !packed) {
        return native_reflect_error_impl("outOfMemory", "failed to marshal reflected arguments");
    }
    for (int64_t index = 0; index < count; ++index) {
        packed[index] = native_array_get_at_impl(values_bits, index);
    }
    int64_t* args = nullptr;
    int64_t arg_count = 0;
    int64_t const validation = native_reflect_prepare_call_runtime_impl(
        callable_bits, packed, count, &args, &arg_count, nullptr);
    vj_heap_free(packed);
    if (validation != 0) return validation;
    void* callable = native_reflect_callable_target_runtime_impl(callable_bits);
    const VjFunctionInfo* function = native_reflect_public_function_runtime_impl(callable);
    bool threw = false;
    int64_t cause = 0;
    int64_t const result = native_reflect_invoke_runtime_impl(
        callable, arg_count, args, &threw, &cause);
    vj_heap_free(args);
    if (threw) {
        return native_reflect_invocation_error_runtime_impl(
            "reflected invocation failed", cause, function ? function->id : 0);
    }
    return native_reflect_box_interface_result_runtime_impl(callable, result);
}

int64_t native_reflect_method_call_impl(int64_t type_id, int64_t method_index,
                                        int64_t receiver_bits, int64_t values_bits) {
    native_register_linked_introspection_metadata_impl();
    if (type_id <= 0 || method_index < 0) {
        return native_reflect_error_impl(
            "invalidArguments", "methodCall requires a valid type and method index");
    }
    const VjTypeMethodInfo* method = vj_introspection_method(
        static_cast<uint32_t>(type_id), static_cast<size_t>(method_index));
    if (!method || method->visibility != VJ_METADATA_PUBLIC ||
        (method->flags & VJ_FUNCTION_REFLECTABLE) == 0 || method->function_id == 0) {
        return native_reflect_error_impl("notReflectable",
                                         "method is not a public reflected method");
    }
    const VjFunctionInfo* function = vj_introspection_function(method->function_id);
    if (!function || !function->name) {
        return native_reflect_error_impl("notReflectable",
                                         "method has no executable function descriptor");
    }
    void* callable = native_reflect_lookup_dispatch_symbol_runtime_impl(function->name);
    if (!callable) {
        return native_reflect_error_impl(
            "notReflectable", "method executable is not registered in this runtime");
    }
    if (!native_array_is_handle_impl(values_bits)) {
        return native_reflect_error_impl(
            "invalidArguments", "methodCall requires an argument array");
    }
    int64_t const explicit_count = native_array_len_impl(values_bits);
    if (explicit_count < 0 || explicit_count >= INT64_MAX) {
        return native_reflect_error_impl(
            "invalidArguments", "methodCall argument array is too large");
    }
    int64_t const count = explicit_count + 1;
    int64_t* input = static_cast<int64_t*>(vj_heap_alloc(
        static_cast<size_t>(count) * sizeof(int64_t)));
    if (!input) {
        return native_reflect_error_impl(
            "outOfMemory", "failed to marshal method arguments");
    }
    input[0] = receiver_bits;
    for (int64_t index = 0; index < explicit_count; ++index) {
        input[index + 1] = native_array_get_at_impl(values_bits, index);
    }
    int64_t* args = nullptr;
    int64_t arg_count = 0;
    int64_t const validation = native_reflect_prepare_call_runtime_impl(
        static_cast<int64_t>(reinterpret_cast<uintptr_t>(callable)), input, count,
        &args, &arg_count, function);
    vj_heap_free(input);
    if (validation != 0) return validation;
    bool threw = false;
    int64_t cause = 0;
    int64_t const result = native_reflect_invoke_runtime_impl(
        callable, arg_count, args, &threw, &cause);
    vj_heap_free(args);
    if (threw) {
        return native_reflect_invocation_error_runtime_impl(
            "reflected invocation failed", cause, function->id);
    }
    const VjTypeInfo* return_type = native_reflect_type_info_impl(function->return_type_id);
    if (return_type && (return_type->kind == VJ_TYPE_INT ||
                        return_type->kind == VJ_TYPE_BOOL ||
                        return_type->kind == VJ_TYPE_FLOAT ||
                        return_type->kind == VJ_TYPE_STRING ||
                        return_type->kind == VJ_TYPE_VOID)) {
        return native_reflect_box_descriptor_result_runtime_impl(function, result);
    }
    return native_reflect_box_interface_result_runtime_impl(callable, result);
}

int64_t native_reflect_call_by_name_impl(const VjNativeString* name, int64_t values_bits) {
    native_register_linked_introspection_metadata_impl();
    int64_t const selected_bits = native_reflect_function_select_impl(name, values_bits);
    const VjTypeInfo* selected_type = native_reflect_value_type_info_impl(selected_bits);
    if (!selected_type || selected_type->kind != VJ_TYPE_INT) return selected_bits;
    int64_t const selected_id = native_unbox_int_value_impl(selected_bits);
    if (selected_id <= 0) {
        return native_reflect_error_impl("notReflectable", "selected function ID is invalid");
    }
    const VjFunctionInfo* function = vj_introspection_function(
        static_cast<uint32_t>(selected_id));
    if (!function || !function->name) {
        return native_reflect_error_impl(
            "notReflectable", "selected function is not registered in this runtime");
    }
    void* callable = native_reflect_lookup_dispatch_symbol_runtime_impl(function->name);
    if (!callable) {
        return native_reflect_error_impl(
            "notReflectable", "selected function is not registered in this runtime");
    }
    if (!native_array_is_handle_impl(values_bits)) {
        return native_reflect_error_impl(
            "invalidArguments", "callByName requires an argument array");
    }
    int64_t const count = native_array_len_impl(values_bits);
    if (count < 0 || count >= INT64_MAX) {
        return native_reflect_error_impl(
            "invalidArguments", "callByName argument array is too large");
    }
    int64_t* input = count > 0
                         ? static_cast<int64_t*>(vj_heap_alloc(
                               static_cast<size_t>(count) * sizeof(int64_t)))
                         : nullptr;
    if (count > 0 && !input) {
        return native_reflect_error_impl(
            "outOfMemory", "failed to marshal callByName arguments");
    }
    for (int64_t index = 0; index < count; ++index) {
        input[index] = native_array_get_at_impl(values_bits, index);
    }
    int64_t* args = nullptr;
    int64_t arg_count = 0;
    int64_t const validation = native_reflect_prepare_call_runtime_impl(
        static_cast<int64_t>(reinterpret_cast<uintptr_t>(callable)), input, count,
        &args, &arg_count, function);
    vj_heap_free(input);
    if (validation != 0) return validation;
    bool threw = false;
    int64_t cause = 0;
    int64_t const result = native_reflect_invoke_runtime_impl(
        callable, arg_count, args, &threw, &cause);
    vj_heap_free(args);
    if (threw) {
        return native_reflect_invocation_error_runtime_impl(
            "reflected invocation failed", cause, function->id);
    }
    const VjTypeInfo* return_type = native_reflect_type_info_impl(function->return_type_id);
    if (return_type && (return_type->kind == VJ_TYPE_INT ||
                        return_type->kind == VJ_TYPE_BOOL ||
                        return_type->kind == VJ_TYPE_FLOAT ||
                        return_type->kind == VJ_TYPE_STRING ||
                        return_type->kind == VJ_TYPE_VOID)) {
        return native_reflect_box_descriptor_result_runtime_impl(function, result);
    }
    return native_reflect_box_interface_result_runtime_impl(callable, result);
}

int64_t native_reflect_type_id_impl(int64_t value_bits) {
    const VjTypeInfo* type = native_reflect_value_type_info_impl(value_bits);
    return type ? static_cast<int64_t>(type->id) : 0;
}

VjNativeString* native_reflect_definition_module_public_impl(void) {
    return native_make_string_cstr_impl(native_reflect_definition_module_impl());
}

int64_t native_reflect_type_id_authorized_impl(int64_t value_bits) {
    const char* module = native_reflect_definition_module_impl();
    const VjTypeInfo* type = native_reflect_value_type_info_impl(value_bits);
    type = module && type ? vj_introspection_type_by_id_authorized(type->id, module) : nullptr;
    return type ? static_cast<int64_t>(type->id) : 0;
}

int64_t native_reflect_type_by_name_authorized_impl(const VjNativeString* name) {
    if (!name || name->length < 0) return 0;
    const char* module = native_reflect_definition_module_impl();
    if (!module) return 0;
    std::string requested(name->chars, static_cast<size_t>(name->length));
    return static_cast<int64_t>(vj_introspection_type_id_by_name_authorized(
        requested.c_str(), module));
}

int64_t native_reflect_authorized_field_count_impl(int64_t type_id) {
    const char* module = native_reflect_definition_module_impl();
    return type_id > 0 && module
               ? static_cast<int64_t>(vj_introspection_authorized_field_count(
                     static_cast<uint32_t>(type_id), module))
               : 0;
}

VjNativeString* native_reflect_type_name_impl(int64_t value_bits) {
    const VjTypeInfo* type = native_reflect_value_type_info_impl(value_bits);
    return native_make_string_cstr_impl(type && type->name ? type->name : "unknown");
}

VjNativeString* native_reflect_kind_of_impl(int64_t value_bits) {
    const VjTypeInfo* type = native_reflect_value_type_info_impl(value_bits);
    return native_make_string_cstr_impl(type ? vj_type_kind_name(type->kind) : "unknown");
}

VjNativeString* native_reflect_value_category_impl(int64_t value_bits) {
    return native_make_string_cstr_impl(
        native_reflect_value_category_runtime_impl(value_bits));
}

bool native_reflect_is_impl(int64_t value_bits, int64_t type_id) {
    return type_id > 0 && native_reflect_type_id_impl(value_bits) == type_id;
}

bool native_reflect_is_assignable_public_impl(int64_t value_bits, int64_t target_type_id) {
    return target_type_id > 0 && native_reflect_assignable_impl(
        value_bits, static_cast<uint32_t>(target_type_id));
}

int64_t native_reflect_field_get_impl(int64_t type_id, int64_t index, int64_t receiver_bits) {
    native_register_linked_introspection_metadata_impl();
    if (type_id <= 0 || index < 0) {
        return native_reflect_error_impl("invalidArguments", "fieldGet requires a valid type ID and index");
    }
    const VjTypeFieldInfo* field = vj_introspection_field(
        static_cast<uint32_t>(type_id), static_cast<size_t>(index));
    if (!field || field->visibility != VJ_METADATA_PUBLIC ||
        (field->flags & VJ_TYPEFIELD_READABLE) == 0) {
        return native_reflect_error_impl("inaccessibleField", "field is not publicly readable");
    }
    if (!native_reflect_object_matches_impl(receiver_bits, static_cast<uint32_t>(type_id),
                                            field->index)) {
        return native_reflect_error_impl("invalidReceiver", "receiver does not match the reflected type");
    }
    return vj_rt_object_get_field(receiver_bits, static_cast<int64_t>(field->index));
}

int64_t native_reflect_authorized_field_get_impl(int64_t type_id, int64_t index,
                                                 int64_t receiver_bits) {
    native_register_linked_introspection_metadata_impl();
    const char* module = native_reflect_definition_module_impl();
    if (type_id <= 0 || index < 0 || !module) {
        return native_reflect_error_impl("invalidArguments", "authorizedFieldGet requires a valid definition module");
    }
    const VjTypeFieldInfo* field = vj_introspection_authorized_field(
        static_cast<uint32_t>(type_id), static_cast<size_t>(index), module);
    if (!field || (field->flags & VJ_TYPEFIELD_READABLE) == 0) {
        return native_reflect_error_impl("inaccessibleField", "field is not readable from the defining module");
    }
    if (!native_reflect_object_matches_impl(receiver_bits, static_cast<uint32_t>(type_id),
                                            field->index)) {
        return native_reflect_error_impl("invalidReceiver", "receiver does not match the reflected type");
    }
    return vj_rt_object_get_field(receiver_bits, static_cast<int64_t>(field->index));
}

int64_t native_reflect_field_set_impl(int64_t type_id, int64_t index, int64_t receiver_bits,
                                      int64_t value_bits) {
    native_register_linked_introspection_metadata_impl();
    if (type_id <= 0 || index < 0) {
        return native_reflect_error_impl("invalidArguments", "fieldSet requires a valid type ID and index");
    }
    const VjTypeFieldInfo* field = vj_introspection_field(
        static_cast<uint32_t>(type_id), static_cast<size_t>(index));
    if (!field || field->visibility != VJ_METADATA_PUBLIC ||
        (field->flags & VJ_TYPEFIELD_WRITABLE) == 0) {
        return native_reflect_error_impl("inaccessibleField", "field is not publicly writable");
    }
    if (!native_reflect_object_matches_impl(receiver_bits, static_cast<uint32_t>(type_id),
                                            field->index)) {
        return native_reflect_error_impl("invalidReceiver", "receiver does not match the reflected type");
    }
    if (field->type_id != 0 && !native_reflect_assignable_impl(value_bits, field->type_id)) {
        return native_reflect_error_impl("argumentTypeMismatch", "field value has an incompatible type");
    }
    vj_rt_object_set_field(receiver_bits, static_cast<int64_t>(field->index), value_bits);
    return native_reflect_box_bool_impl(true);
}

int64_t native_reflect_authorized_field_set_impl(int64_t type_id, int64_t index,
                                                 int64_t receiver_bits, int64_t value_bits) {
    native_register_linked_introspection_metadata_impl();
    const char* module = native_reflect_definition_module_impl();
    if (type_id <= 0 || index < 0 || !module) {
        return native_reflect_error_impl("invalidArguments", "authorizedFieldSet requires a valid definition module");
    }
    const VjTypeFieldInfo* field = vj_introspection_authorized_field(
        static_cast<uint32_t>(type_id), static_cast<size_t>(index), module);
    if (!field || (field->flags & VJ_TYPEFIELD_WRITABLE) == 0) {
        return native_reflect_error_impl("inaccessibleField", "field is not writable from the defining module");
    }
    if (!native_reflect_object_matches_impl(receiver_bits, static_cast<uint32_t>(type_id),
                                            field->index)) {
        return native_reflect_error_impl("invalidReceiver", "receiver does not match the reflected type");
    }
    if (field->type_id != 0 && !native_reflect_assignable_impl(value_bits, field->type_id)) {
        return native_reflect_error_impl("argumentTypeMismatch", "field value has an incompatible type");
    }
    vj_rt_object_set_field(receiver_bits, static_cast<int64_t>(field->index), value_bits);
    return native_reflect_box_bool_impl(true);
}

int64_t native_reflect_construct_impl(int64_t type_id, int64_t values_bits) {
    native_register_linked_introspection_metadata_impl();
    const VjTypeInfo* type = type_id > 0
                                 ? native_reflect_type_info_impl(static_cast<uint32_t>(type_id))
                                 : nullptr;
    if (!type || !vj_type_is_public(type) || type->kind != VJ_TYPE_STRUCT) {
        return native_reflect_error_impl("notConstructible",
                                        "only public struct types are reflect-constructible");
    }
    if (!native_reflect_construct_source_valid_impl(values_bits)) {
        return native_reflect_error_impl("invalidArguments",
                                        "construct requires a field-value object");
    }
    int64_t const object = native_reflect_construct_new_object_impl(
        static_cast<int64_t>(type->field_count), static_cast<int64_t>(type->id));
    if (!object) return native_reflect_error_impl("outOfMemory", "failed to allocate reflected struct");
    for (size_t index = 0; index < type->field_count; ++index) {
        const VjTypeFieldInfo* field = vj_type_field(type, index);
        if (!field || field->visibility != VJ_METADATA_PUBLIC ||
            (field->flags & VJ_TYPEFIELD_READABLE) == 0) {
            return native_reflect_error_impl("notConstructible", "struct contains a non-public field");
        }
        native_reflect_construct_set_field_name_impl(object, static_cast<int64_t>(index), field->name);
        int64_t value_bits = 0;
        if (!native_reflect_construct_source_field_impl(values_bits, field->name, &value_bits)) {
            return native_reflect_error_impl("missingField",
                                            "constructed value is missing a declared field");
        }
        if (field->type_id != 0 &&
            !native_reflect_construct_field_assignable_impl(value_bits, field->type_id)) {
            return native_reflect_error_impl("argumentTypeMismatch",
                                            "constructed field type is incompatible");
        }
        native_reflect_construct_set_field_impl(object, static_cast<int64_t>(index), value_bits);
    }
    return native_reflect_construct_track_object_impl(object);
}

int64_t native_reflect_module_by_name_impl(const VjNativeString* name) {
    native_register_linked_introspection_metadata_impl();
    return name ? static_cast<int64_t>(vj_introspection_module_by_name(name->chars)) : 0;
}

int64_t native_reflect_module_of_type_impl(int64_t type_id) {
    native_register_linked_introspection_metadata_impl();
    return type_id > 0 ? static_cast<int64_t>(vj_introspection_module_of_type(
        static_cast<uint32_t>(type_id))) : 0;
}

VjNativeString* native_reflect_module_name_impl(int64_t module_id) {
    native_register_linked_introspection_metadata_impl();
    if (module_id <= 0) return native_make_string_cstr_impl("");
    const VjModuleInfo* module = vj_introspection_module(static_cast<uint32_t>(module_id));
    return native_make_string_cstr_impl(module && module->name ? module->name : "");
}

VjNativeString* native_reflect_module_path_impl(int64_t module_id) {
    native_register_linked_introspection_metadata_impl();
    if (module_id <= 0) return native_make_string_cstr_impl("");
    const char* path = vj_introspection_module_path(static_cast<uint32_t>(module_id));
    return native_make_string_cstr_impl(path ? path : "");
}

VjNativeString* native_reflect_module_documentation_impl(int64_t module_id) {
    native_register_linked_introspection_metadata_impl();
    if (module_id <= 0) return native_make_string_cstr_impl("");
    const char* documentation = vj_introspection_module_documentation(
        static_cast<uint32_t>(module_id));
    return native_make_string_cstr_impl(documentation ? documentation : "");
}

int64_t native_reflect_module_source_length_impl(int64_t module_id) {
    native_register_linked_introspection_metadata_impl();
    return module_id > 0 ? static_cast<int64_t>(vj_introspection_module_source_length(
        static_cast<uint32_t>(module_id))) : 0;
}

int64_t native_reflect_module_source_identity_impl(int64_t module_id) {
    native_register_linked_introspection_metadata_impl();
    return module_id > 0 ? static_cast<int64_t>(vj_introspection_module_source_identity(
        static_cast<uint32_t>(module_id))) : 0;
}

VjNativeString* native_reflect_module_source_slice_impl(int64_t module_id, int64_t start,
                                                         int64_t end) {
    native_register_linked_introspection_metadata_impl();
    if (module_id <= 0 || start < 0 || end < 0) return native_make_string_impl("", 0);
    const uint8_t* data = nullptr;
    size_t length = 0;
    if (!vj_introspection_module_source_slice(static_cast<uint32_t>(module_id),
                                              static_cast<size_t>(start),
                                              static_cast<size_t>(end), &data, &length)) {
        return native_make_string_impl("", 0);
    }
    return native_make_string_impl(reinterpret_cast<const char*>(data), length);
}

int64_t native_reflect_module_artifact_id_impl(int64_t module_id) {
    native_register_linked_introspection_metadata_impl();
    return module_id > 0 ? static_cast<int64_t>(vj_introspection_module_artifact_id(
        static_cast<uint32_t>(module_id))) : 0;
}

int64_t native_reflect_module_artifact_identity_impl(int64_t module_id) {
    native_register_linked_introspection_metadata_impl();
    return module_id > 0 ? static_cast<int64_t>(vj_introspection_module_artifact_identity(
        static_cast<uint32_t>(module_id))) : 0;
}

int64_t native_reflect_module_export_count_impl(int64_t module_id) {
    native_register_linked_introspection_metadata_impl();
    return module_id > 0 ? static_cast<int64_t>(vj_introspection_module_export_count(
        static_cast<uint32_t>(module_id))) : 0;
}

VjNativeString* native_reflect_module_export_name_impl(int64_t module_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (module_id <= 0 || index < 0) return native_make_string_cstr_impl("");
    const VjModuleExportInfo* entry = vj_introspection_module_export(
        static_cast<uint32_t>(module_id), static_cast<size_t>(index));
    return native_make_string_cstr_impl(entry && entry->name ? entry->name : "");
}

VjNativeString* native_reflect_module_export_origin_module_impl(int64_t module_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (module_id <= 0 || index < 0) return native_make_string_cstr_impl("");
    return native_make_string_cstr_impl(vj_introspection_module_export_origin_module(
        static_cast<uint32_t>(module_id), static_cast<size_t>(index)));
}

VjNativeString* native_reflect_module_export_origin_name_impl(int64_t module_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (module_id <= 0 || index < 0) return native_make_string_cstr_impl("");
    return native_make_string_cstr_impl(vj_introspection_module_export_origin_name(
        static_cast<uint32_t>(module_id), static_cast<size_t>(index)));
}

int64_t native_reflect_module_export_kind_impl(int64_t module_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (module_id <= 0 || index < 0) return -1;
    const VjModuleExportInfo* entry = vj_introspection_module_export(
        static_cast<uint32_t>(module_id), static_cast<size_t>(index));
    return entry ? static_cast<int64_t>(entry->kind) : -1;
}

int64_t native_reflect_module_export_type_id_impl(int64_t module_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (module_id <= 0 || index < 0) return 0;
    const VjModuleExportInfo* entry = vj_introspection_module_export(
        static_cast<uint32_t>(module_id), static_cast<size_t>(index));
    return entry ? static_cast<int64_t>(entry->type_id) : 0;
}

int64_t native_reflect_module_export_function_id_impl(int64_t module_id, int64_t index) {
    native_register_linked_introspection_metadata_impl();
    if (module_id <= 0 || index < 0) return 0;
    const VjModuleExportInfo* entry = vj_introspection_module_export(
        static_cast<uint32_t>(module_id), static_cast<size_t>(index));
    return entry ? static_cast<int64_t>(entry->function_id) : 0;
}

}  // namespace vj::runtime

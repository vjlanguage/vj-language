/**
 * @file introspection.h
 * @brief Read-only runtime value introspection.
 */

#ifndef VJ_INTROSPECTION_HPP
#define VJ_INTROSPECTION_HPP

#include "vj/types.hpp"
#include "vj/value.hpp"

struct VjIntrospectionValue {
    VjTypeKind kind;
    uint32_t type_id;
    const VjTypeInfo* type;
};

/** Resolve a runtime value to its canonical kind and descriptor. */
bool vj_introspection_value(VjValue value, VjIntrospectionValue* out);

/** Resolve a runtime value to its canonical descriptor, or NULL. */
const VjTypeInfo* vj_introspection_type_of(VjValue value);
/** Resolve a runtime value with explicit definition-module authority. */
const VjTypeInfo* vj_introspection_type_of_authorized(VjValue value,
                                                       const char* module_name);
/** Resolve a public canonical descriptor by stable type ID. */
const VjTypeInfo* vj_introspection_type_by_id(uint32_t type_id);
/** Resolve a type with explicit definition-module authority. */
const VjTypeInfo* vj_introspection_type_by_id_authorized(uint32_t type_id,
                                                          const char* module_name);
/** Resolve a type name with explicit definition-module authority. */
uint32_t vj_introspection_type_id_by_name_authorized(const char* name,
                                                      const char* module_name);
/** Return the diagnostic name for a public type ID, or an empty string. */
const char* vj_introspection_type_name_by_id(uint32_t type_id);
/** Return the canonical kind name for a public type ID, or "unknown". */
const char* vj_introspection_kind_by_type_id(uint32_t type_id);
/** Return the runtime representation category, including opaque substrate kinds. */
const char* vj_introspection_value_category(VjValue value);
uint32_t vj_introspection_type_element_id(uint32_t type_id);
uint32_t vj_introspection_type_key_id(uint32_t type_id);
uint32_t vj_introspection_type_value_id(uint32_t type_id);
uint32_t vj_introspection_type_parent_id(uint32_t type_id);
size_t vj_introspection_type_parent_count(uint32_t type_id);
uint32_t vj_introspection_type_parent_id_at(uint32_t type_id, size_t index);
/** Return the number of unique public types reachable from a type graph root. */
size_t vj_introspection_type_reachable_count(uint32_t type_id);
/** Return a deterministic, cycle-safe reachable type ID; root is index zero. */
uint32_t vj_introspection_type_reachable_id_at(uint32_t type_id, size_t index);

/** Test whether a runtime value has the requested canonical type ID. */
bool vj_introspection_is(VjValue value, uint32_t type_id);

/** Test assignability from the runtime value's type to a target type ID. */
bool vj_introspection_is_assignable(VjValue value, uint32_t target_type_id);

/**
 * Normalize a value for a reflected parameter without invoking user code.
 * The current policy permits exact assignability and widening int-to-float;
 * unsupported narrowing or structural conversions return false.
 */
bool vj_introspection_coerce(VjValue value, uint32_t target_type_id, VjValue* out);

/** Read the ordered public field descriptors of a type ID. */
size_t vj_introspection_field_count(uint32_t type_id);
const VjTypeFieldInfo* vj_introspection_field(uint32_t type_id, size_t index);
size_t vj_introspection_authorized_field_count(uint32_t type_id,
                                                const char* module_name);
const VjTypeFieldInfo* vj_introspection_authorized_field(uint32_t type_id, size_t index,
                                                          const char* module_name);
const char* vj_introspection_field_documentation(uint32_t type_id, size_t index);
VjFieldDefaultKind vj_introspection_field_default_kind(uint32_t type_id, size_t index);
uint32_t vj_introspection_field_default_source_line(uint32_t type_id, size_t index);
uint32_t vj_introspection_field_default_source_column(uint32_t type_id, size_t index);
uint32_t vj_introspection_field_default_source_offset(uint32_t type_id, size_t index);
uint32_t vj_introspection_field_default_source_end_offset(uint32_t type_id, size_t index);
VjMetadataVisibility vj_introspection_field_visibility(uint32_t type_id, size_t index);
uint32_t vj_introspection_type_artifact_id(uint32_t type_id);
uint64_t vj_introspection_type_artifact_identity(uint32_t type_id);
const char* vj_introspection_type_documentation(uint32_t type_id);
uint32_t vj_introspection_type_source_start_offset(uint32_t type_id);
uint32_t vj_introspection_type_source_end_offset(uint32_t type_id);

/** Read the ordered method descriptors of a type ID. */
size_t vj_introspection_method_count(uint32_t type_id);
const VjTypeMethodInfo* vj_introspection_method(uint32_t type_id, size_t index);
const char* vj_introspection_method_documentation(uint32_t type_id, size_t index);

/** Read generic parameter descriptors of a type ID. */
size_t vj_introspection_parameter_count(uint32_t type_id);
const VjTypeParameterInfo* vj_introspection_parameter(uint32_t type_id, size_t index);
uint32_t vj_introspection_parameter_constraint_type_id(uint32_t type_id, size_t index);
uint32_t vj_introspection_parameter_default_type_id(uint32_t type_id, size_t index);
/** Read concrete arguments applied to a generic type. */
size_t vj_introspection_argument_count(uint32_t type_id);
const VjTypeArgumentInfo* vj_introspection_argument(uint32_t type_id, size_t index);
uint32_t vj_introspection_argument_type_id(uint32_t type_id, size_t index);
/** Read concrete arguments applied to a generic type. */

/** Read declaration-ordered enum variants of a type ID. */
size_t vj_introspection_variant_count(uint32_t type_id);
const VjTypeVariantInfo* vj_introspection_variant(uint32_t type_id, size_t index);
uint32_t vj_introspection_variant_payload_type_id(uint32_t type_id, size_t index);
size_t vj_introspection_variant_payload_count(uint32_t type_id, size_t index);
uint32_t vj_introspection_variant_payload_type_id_at(uint32_t type_id, size_t variant_index,
                                                     size_t payload_index);

/** Read public function descriptors by stable function ID or exported name. */
uint32_t vj_introspection_function_by_name(const char* name);
/** Resolve a runtime frame name, including private compiler-generated functions. */
uint32_t vj_introspection_function_by_runtime_name(const char* name);
size_t vj_introspection_function_candidate_count(const char* name);
uint32_t vj_introspection_function_candidate_id(const char* name, size_t index);
VjFunctionSelectionStatus vj_introspection_function_select(
    const char* name, const uint32_t* argument_type_ids, size_t argument_count,
    uint32_t* out_function_id);
const VjFunctionInfo* vj_introspection_function(uint32_t function_id);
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
size_t vj_introspection_function_debug_local_count(uint32_t function_id);
const VjFunctionDebugLocalInfo* vj_introspection_function_debug_local(uint32_t function_id,
                                                                     size_t index);
size_t vj_introspection_function_capture_count(uint32_t function_id);
const VjFunctionCaptureInfo* vj_introspection_function_capture(uint32_t function_id,
                                                                size_t index);
uint32_t vj_introspection_function_artifact_id(uint32_t function_id);
uint64_t vj_introspection_function_artifact_identity(uint32_t function_id);
uint8_t vj_introspection_function_metadata_profile(uint32_t function_id);
bool vj_introspection_function_profile(uint32_t function_id,
                                       VjFunctionProfileInfo* out);
uint64_t vj_introspection_function_call_count(uint32_t function_id);
uint64_t vj_introspection_function_total_time_ns(uint32_t function_id);
bool vj_introspection_function_is_callable(uint32_t function_id);
VjMetadataVisibility vj_introspection_function_visibility(uint32_t function_id);
size_t vj_introspection_function_parameter_count(uint32_t function_id);
const VjFunctionParameterInfo* vj_introspection_function_parameter(uint32_t function_id,
                                                                   size_t index);
VjFunctionDefaultKind vj_introspection_function_parameter_default_kind(uint32_t function_id,
                                                                       size_t index);
uint32_t vj_introspection_function_parameter_default_source_line(uint32_t function_id,
                                                                  size_t index);
uint32_t vj_introspection_function_parameter_default_source_column(uint32_t function_id,
                                                                     size_t index);
uint32_t vj_introspection_function_parameter_default_source_offset(uint32_t function_id,
                                                                   size_t index);
uint32_t vj_introspection_function_parameter_default_source_end_offset(uint32_t function_id,
                                                                        size_t index);

/** Read an authorized public field from a matching runtime object. */
VjValue vj_introspection_field_get(VjValue receiver, uint32_t type_id, size_t index,
                                   const char** error_code);
/** Read a field with explicit defining-module authority. */
VjValue vj_introspection_field_get_authorized(VjValue receiver, uint32_t type_id,
                                              size_t index, const char* module_name,
                                              const char** error_code);
bool vj_introspection_field_set(VjValue receiver, uint32_t type_id, size_t index,
                                VjValue value, const char** error_code);
bool vj_introspection_field_set_authorized(VjValue receiver, uint32_t type_id, size_t index,
                                           VjValue value, const char* module_name,
                                           const char** error_code);

/** Read the registered module/export graph by stable module ID. */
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

#endif

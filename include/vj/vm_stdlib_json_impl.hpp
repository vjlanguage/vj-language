#pragma once

#include "vj/json.hpp"
#include "vj/vm.hpp"

namespace vj::vm {

VjValue vj_vm_json_value_to_vj_value_impl(const VjJsonValue* value);
bool vj_vm_coerce_float_array_elements_impl(VjValue value, size_t array_depth);
bool vj_vm_workflow_value_to_json_impl(VjValue value, char** out_text, size_t* out_length);
// Serialize one VJ value into an owned runtime buffer for native transport
// sinks. The caller releases out_text with vj_heap_free().
bool vj_vm_json_stringify_value_owned_impl(VjValue value, char** out_text,
                                           size_t* out_length) noexcept;
void vj_stdlib_register_json_impl(VjVM* vm);
// Artifact construction queries the registration owner for exact native
// dependencies, including calls inserted by compiler lowering.
bool vj_vm_json_native_binding_exists_impl(const char* name, size_t length);

// Internal virtual-key lowering primitives, not public snapshot replacements.
// The caller must root source and prove it remains unchanged until all borrowed
// bytes have been consumed. No allocation, user callback, GC or VM reentry occurs.
// Unsupported targets/types/indices leave outputs untouched and require the
// ordinary snapshot path. Key bytes are length-delimited (may contain NUL).
bool vj_vm_try_json_keys_count_impl(const VjNative* target, VjValue source, size_t* count);
bool vj_vm_is_canonical_json_keys_impl(const VjNative* target);
// Materializes the canonical snapshot, not a rebound user implementation.
// Caller owns source rooting. Failure leaves result untouched and reports OOM
// to the active VM; no partial array is published. No user callbacks/reentry.
bool vj_vm_materialize_json_keys_impl(VjValue source, VjValue* result);
// Indexed lookup is linear; loop lowering must not assume constant-time access.
bool vj_vm_try_json_key_bytes_impl(const VjNative* target, VjValue source, size_t index,
                                 const char** bytes, size_t* length);
// Compare one borrowed ASCII JSON key against a string using canonical
// case-insensitive lowering semantics. A false result means the optimized
// caller must resume the original key materialization path.
bool vj_vm_try_json_key_lowercase_equal_impl(const VjNative* keys_target,
                                            const VjNative* lowercase_target,
                                            VjValue source, size_t index,
                                            VjValue rhs, VjValue* result);
// Invoke the canonical compiler-generated static-object setter with a raw
// integer value. The caller has already guarded the native target and owns
// the VM activation; this helper preserves the existing boxed implementation
// as the semantic authority without creating a graph-level integer box.
bool vj_vm_is_canonical_json_static_object_set_impl(const VjNative* target);
bool vj_vm_json_static_object_set_i64_impl(VjVM* vm, VjValue object,
                                           VjValue key, int64_t value);
bool vj_vm_is_canonical_json_static_object_set_string_impl(const VjNative* target);
bool vj_vm_json_static_object_set_string_impl(VjVM* vm, VjValue object,
                                              VjValue key, VjValue value);
bool vj_vm_is_canonical_json_static_object_set_array_impl(const VjNative* target);
bool vj_vm_is_canonical_json_static_object_new_impl(const VjNative* target);
// Build one compiler-generated static JSON object from ordered tagged
// key/value arrays. The caller owns precise rooting for every input value.
bool vj_vm_json_static_object_new_init_fields_impl(
    VjVM* vm, const VjValue* keys, const VjValue* values,
    size_t field_count, VjValue* result);
// Mixed form used by the optimizing compiler. Bits selected by int64_mask are
// raw signed INT64 values in the spill/root window; all other values retain
// their tagged representation until the JSON object store publishes them.
bool vj_vm_json_static_object_new_init_fields_mixed_impl(
    VjVM* vm, const VjValue* keys, const VjValue* values,
    size_t field_count, VjValue* result, uint64_t int64_mask);

} // namespace vj::vm

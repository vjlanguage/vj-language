#pragma once

#include "vj/vm.hpp"

extern "C" bool vj_vm_try_http_frame_field_bits_impl(
    uint64_t value_bits, uint32_t field_index, uint64_t* result_bits);
extern "C" bool vj_vm_is_http_frame_value_impl(uint64_t value_bits);
extern "C" bool vj_vm_http_frame_type_is_impl(uint64_t value_bits,
                                               uint32_t type_id);
extern "C" bool vj_vm_try_http_frame_response_headers_sent_impl(
    uint64_t value_bits, bool* result);
extern "C" bool vj_vm_try_http_frame_response_is_head_request_impl(
    uint64_t value_bits, bool* result);

namespace vj::vm {

VjResult vj_vm_load_module_impl(VjVM* vm, BCModule* module);
VjResult vj_vm_select_entry_module_impl(VjVM* vm, BCModule* module);
VjResult vj_vm_load_file_impl(VjVM* vm, const char* filename);
VjResult vj_vm_load_bytes_impl(VjVM* vm, const uint8_t* data, size_t size);
VjValue vj_vm_read_module_constant_impl(VjVM* vm, const BCModule* module, size_t index);
VjObject* vj_vm_new_typed_object_impl(VjVM* vm, const BCModule* module,
                                      uint32_t type_index);
bool vj_vm_array_push_typed_db_row_impl(VjVM* vm, const BCModule* module,
                                        VjValue collection, VjValue result_id,
                                        uint32_t type_index, uint32_t spec_index,
                                        VjValue* result);
bool vj_vm_array_has_typed_db_rows_impl(const VjArray* array);
bool vj_vm_array_materialize_typed_db_rows_impl(VjArray* array);
VjValue vj_vm_array_get_typed_db_row_field_impl(const VjArray* array,
                                                size_t row_index,
                                                size_t field_index);
size_t vj_vm_array_typed_db_row_field_count_impl(const VjArray* array);
VjString* vj_vm_array_get_typed_db_row_field_name_impl(const VjArray* array,
                                                      size_t field_index);
void vj_vm_mark_array_typed_db_rows_impl(const VjArray* array);
void vj_vm_destroy_array_typed_db_rows_impl(VjArray* array);
bool vj_vm_set_object_field_impl(VjVM* vm, VjValue instance,
                                 uint32_t field_index, VjValue value);
bool vj_vm_get_object_field_impl(VjVM* vm, VjValue instance,
                                 uint32_t field_index, VjValue* result);
// Try the owner-local HTTP capability representation used by synchronous
// fixed-frame entries. A false result means the value is an ordinary VM value
// and must continue through the normal object field path.
bool vj_vm_try_get_http_frame_field_impl(VjValue instance,
                                         uint32_t field_index, VjValue* result);
bool vj_vm_get_indexed_value_impl(VjVM* vm, VjValue collection,
                                  VjValue index, VjValue* result);
bool vj_vm_load_global_binding_impl(VjVM* vm, const BCModule* module,
                                    uint32_t constant_index, VjValue* result);
bool vj_vm_peek_global_binding_impl(VjVM* vm, const BCModule* module,
                                    uint32_t constant_index, VjValue* result);
bool vj_vm_peek_static_call_target_impl(VjVM* vm, const BCModule* module,
                                        uint32_t constant_index,
                                        const char* name, VjValue* result);
bool vj_vm_store_global_binding_impl(VjVM* vm, const BCModule* module,
                                     uint32_t constant_index, VjValue value);
bool vj_vm_compare_values_impl(VjVM* vm, VjValue lhs, VjValue rhs,
                               BCOpcode opcode, VjValue* result);
bool vj_vm_add_values_impl(VjVM* vm, VjValue lhs, VjValue rhs,
                           VjValue* result);

} // namespace vj::vm

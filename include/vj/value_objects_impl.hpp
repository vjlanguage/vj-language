#pragma once

#include "vj/value.hpp"

namespace vj::vm {

VjObject* vj_object_new_impl(uint32_t type_id, size_t field_count);
VjObject* vj_object_new_with_shared_field_names_impl(uint32_t type_id,
                                                     size_t field_count,
                                                     VjString** field_names);
// Allocate a typed object with private storage immediately after its inline
// fields. The storage is part of the GC object allocation and is not visible
// through the public field contract. This is reserved for owner-local runtime
// state whose lifetime is exactly the object's lifetime.
VjObject* vj_object_new_with_shared_field_names_and_tail_impl(
    uint32_t type_id, size_t field_count, VjString** field_names,
    size_t tail_bytes);
void vj_object_set_field_name_impl(VjObject* obj, size_t index, VjString* name);
bool vj_object_set_field_impl(VjObject* obj, size_t index, VjValue value);
bool vj_object_materialize_field_impl(VjObject* obj, size_t index);
bool vj_object_set_lazy_source_impl(VjObject* obj,
                                    VjValue (*loader)(void*, size_t),
                                    void (*destroyer)(void*), void* context);
// Attach a caller-provided lazy-loaded bitmap. Borrowed storage remains owned
// by the lazy context and must outlive the object until destroyer runs.
bool vj_object_set_lazy_source_with_storage_impl(
    VjObject* obj, VjValue (*loader)(void*, size_t), void (*destroyer)(void*),
    void* context, uint8_t* loaded, bool loaded_owned);
VjInterface* vj_interface_new_impl(VjObject* data, VjVTable* vtable, uint32_t interface_id);
VjVTable* vj_vtable_new_impl(uint32_t interface_id, uint32_t impl_type_id, size_t method_count);
bool vj_vtable_set_method_impl(VjVTable* vtable, size_t method_index, VjVTableEntry entry);
void vj_vtable_destroy_impl(VjVTable* vtable);
const VjVTableEntry* vj_interface_get_method_impl(const VjInterface* interface_value,
                                                  uint32_t interface_id, size_t method_index);
VjValue vj_value_int64_boxed_impl(int64_t value);

} // namespace vj::vm

#pragma once

#include "vj/value.hpp"

namespace vj::vm {

const VjObj* vj_get_all_objects_impl();
// Internal owner-list mutation for GC integration and runtime tests only.
VjObj** vj_get_all_objects_ref_impl();
size_t vj_get_bytes_allocated_impl();
void vj_value_allocation_meter_init_impl(VjValueAllocationMeter* meter);
void* vj_value_allocation_meter_enter_impl(VjValueAllocationMeter* meter);
void vj_value_allocation_meter_leave_impl(void* previous_meter);

} // namespace vj::vm

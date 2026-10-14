#pragma once

#include "vj/callframe.hpp"

namespace vj::vm {

VjCallStack* vj_callstack_create_impl(size_t max_depth);
void vj_callstack_destroy_impl(VjCallStack* stack);
VjCallFrame* vj_callstack_push_impl(VjCallStack* stack, VjClosure* closure, VjValue* slots);
VjCallFrame* vj_callstack_pop_impl(VjCallStack* stack);
VjCallFrame* vj_callstack_current_impl(VjCallStack* stack);
VjCallFrame* vj_callstack_get_impl(VjCallStack* stack, size_t depth);
size_t vj_callstack_depth_impl(VjCallStack* stack);
bool vj_callstack_empty_impl(VjCallStack* stack);
void vj_callstack_reset_impl(VjCallStack* stack);
VjUpvalue* vj_upvalue_create_impl(VjVM* vm, VjValue* slot);
void vj_upvalue_close_impl(VjUpvalue* upvalue);
void vj_upvalues_close_above_impl(VjVM* vm, VjValue* last);
VjUpvalue* vj_upvalue_capture_impl(VjVM* vm, VjValue* slot);

} // namespace vj::vm

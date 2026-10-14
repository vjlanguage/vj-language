#pragma once

#include "vj/stack.hpp"

namespace vj::vm {

bool vj_stack_init_impl(VjStack* stack);
void vj_stack_destroy_impl(VjStack* stack);
void vj_stack_reset_impl(VjStack* stack);
bool vj_stack_push_impl(VjStack* stack, VjValue value);
VjValue vj_stack_pop_impl(VjStack* stack);
VjValue vj_stack_peek_impl(VjStack* stack, size_t distance);
void vj_stack_set_slot_impl(VjStack* stack, size_t slot, VjValue value);
VjValue vj_stack_get_slot_impl(VjStack* stack, size_t slot);
void vj_stack_pop_n_impl(VjStack* stack, size_t count);
bool vj_stack_push_frame_impl(VjStack* stack, VjClosure* closure, int arg_count);
VjCallFrame* vj_stack_pop_frame_impl(VjStack* stack);
VjUpvalue* vj_stack_capture_upvalue_impl(VjStack* stack, VjValue* local);
void vj_stack_close_upvalues_impl(VjStack* stack, VjValue* last);
void vj_stack_print_trace_impl(VjStack* stack);
size_t vj_stack_trace_to_string_impl(VjStack* stack, char* buffer, size_t buffer_size);
void vj_stack_get_stats_impl(VjStack* stack, VjStackStats* stats);
void vj_stack_print_impl(VjStack* stack);

} // namespace vj::vm

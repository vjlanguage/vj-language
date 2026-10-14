/** @file vj_native_l5_budget_interop.cpp */
#include "vj/runtime/vj_native_l5_budget_impl.hpp"

extern "C" {
void vj_l5_native_budget_set(uint64_t max_instructions) {
    vj::runtime::l5_native_budget_set_impl(max_instructions);
}

void vj_l5_native_allocation_budget_set(uint64_t max_allocations) {
    vj::runtime::l5_native_allocation_budget_set_impl(max_allocations);
}

void vj_l5_native_allocation_count_reset(void) {
    vj::runtime::l5_native_allocation_count_reset_impl();
}

bool vj_l5_native_allocation_limit_exceeded(void) {
    return vj::runtime::l5_native_allocation_limit_exceeded_impl();
}

void vj_l5_native_cancel_flag_set(const volatile uint8_t* flag) {
    vj::runtime::l5_native_cancel_flag_set_impl(flag);
}

bool vj_l5_native_tick(void) {
    return vj::runtime::l5_native_tick_impl();
}

uint64_t vj_l5_native_instruction_count(void) {
    return vj::runtime::l5_native_instruction_count_impl();
}
}

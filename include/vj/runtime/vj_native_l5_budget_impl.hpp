#pragma once

#include <stdint.h>

namespace vj::runtime {

void l5_native_budget_set_impl(uint64_t max_instructions);
void l5_native_allocation_budget_set_impl(uint64_t max_allocations);
void l5_native_allocation_count_reset_impl(void);
bool l5_native_allocation_limit_exceeded_impl(void);
void l5_native_cancel_flag_set_impl(const volatile uint8_t* flag);
bool l5_native_tick_impl(void);
uint64_t l5_native_instruction_count_impl(void);
bool l5_native_allocation_permitted_impl(void);

}  // namespace vj::runtime

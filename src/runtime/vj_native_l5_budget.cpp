/** @file vj_native_l5_budget.cpp */
#include "vj/runtime/vj_native_l5_budget_impl.hpp"

#include <cstdint>
#include <cstdlib>

namespace vj::runtime {

namespace {

thread_local uint64_t g_l5_native_instruction_limit = UINT64_MAX;
thread_local uint64_t g_l5_native_instruction_count = 0;
thread_local uint64_t g_l5_native_allocation_limit = UINT64_MAX;
thread_local uint64_t g_l5_native_allocation_count = 0;
thread_local bool g_l5_native_allocation_limit_exceeded = false;
thread_local const volatile uint8_t* g_l5_native_cancel_flag = nullptr;
constexpr int kL5NativeCancelledExit = 77;

}  // namespace

void l5_native_budget_set_impl(uint64_t max_instructions) {
    g_l5_native_instruction_limit = max_instructions;
    g_l5_native_instruction_count = 0;
}

void l5_native_allocation_budget_set_impl(uint64_t max_allocations) {
    g_l5_native_allocation_limit = max_allocations;
    g_l5_native_allocation_count = 0;
    g_l5_native_allocation_limit_exceeded = false;
}

void l5_native_allocation_count_reset_impl(void) {
    g_l5_native_allocation_count = 0;
    g_l5_native_allocation_limit_exceeded = false;
}

bool l5_native_allocation_permitted_impl(void) {
    if (g_l5_native_allocation_count >= g_l5_native_allocation_limit) {
        g_l5_native_allocation_limit_exceeded = true;
        return false;
    }
    ++g_l5_native_allocation_count;
    return true;
}

bool l5_native_allocation_limit_exceeded_impl(void) {
    return g_l5_native_allocation_limit_exceeded;
}

void l5_native_cancel_flag_set_impl(const volatile uint8_t* flag) {
    g_l5_native_cancel_flag = flag;
}

bool l5_native_tick_impl(void) {
    if (g_l5_native_cancel_flag && *g_l5_native_cancel_flag != 0) {
        std::_Exit(kL5NativeCancelledExit);
    }
    if (g_l5_native_instruction_count == UINT64_MAX) {
        std::abort();
    }
    ++g_l5_native_instruction_count;
    if (g_l5_native_instruction_count > g_l5_native_instruction_limit) {
        std::abort();
    }
    return true;
}

uint64_t l5_native_instruction_count_impl(void) {
    return g_l5_native_instruction_count;
}

}  // namespace vj::runtime

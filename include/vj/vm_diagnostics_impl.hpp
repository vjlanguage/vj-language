#pragma once

#include "vj/vm.hpp"

namespace vj::vm {

void vj_vm_get_stats_impl(VjVM* vm, VjVMStats* stats);
void vj_vm_print_stats_impl(VjVM* vm);
void vj_vm_enable_tracing_impl(VjVM* vm, bool enabled);
void vj_vm_print_stack_impl(VjVM* vm);
void vj_vm_disassemble_instruction_impl(VjVM* vm);

}  // namespace vj::vm

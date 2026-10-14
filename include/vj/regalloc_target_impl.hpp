#pragma once

#include "vj/regalloc.hpp"

namespace vj::ir {

TargetMachine* target_machine_create_impl(TargetArch arch);
void target_machine_destroy_impl(TargetMachine* tm);
const char* target_machine_name_impl(const TargetMachine* tm);
TargetMachine* target_machine_create_generic_impl(size_t gpr_count, size_t fpr_count);
TargetMachine* target_machine_x86_64_impl(void);
TargetMachine* target_machine_arm64_impl(void);
TargetMachine* target_machine_riscv64_impl(void);
TargetMachine* target_machine_vj_reg_vm_impl(void);

}  // namespace vj::ir

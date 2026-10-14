#include "vj/regalloc.hpp"
#include "vj/regalloc_target_impl.hpp"

TargetMachine* target_machine_create(TargetArch arch) {
    return vj::ir::target_machine_create_impl(arch);
}
void target_machine_destroy(TargetMachine* tm) {
    vj::ir::target_machine_destroy_impl(tm);
}
const char* target_machine_name(const TargetMachine* tm) {
    return vj::ir::target_machine_name_impl(tm);
}
TargetMachine* target_machine_create_generic(size_t gpr_count, size_t fpr_count) {
    return vj::ir::target_machine_create_generic_impl(gpr_count, fpr_count);
}
TargetMachine* target_machine_x86_64(void) {
    return vj::ir::target_machine_x86_64_impl();
}
TargetMachine* target_machine_arm64(void) {
    return vj::ir::target_machine_arm64_impl();
}
TargetMachine* target_machine_riscv64(void) {
    return vj::ir::target_machine_riscv64_impl();
}
TargetMachine* target_machine_vj_reg_vm(void) {
    return vj::ir::target_machine_vj_reg_vm_impl();
}

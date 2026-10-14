#include "vj/backend.hpp"
#include "vj/backend_targets_impl.hpp"

Backend* backend_bytecode_create(void) { return vj::codegen::backend_bytecode_create_impl(); }
Backend* backend_x86_64_create(void) { return vj::codegen::backend_x86_64_create_impl(); }
Backend* backend_arm64_create(void) { return vj::codegen::backend_arm64_create_impl(); }
Backend* backend_riscv64_create(void) { return vj::codegen::backend_riscv64_create_impl(); }
Backend* backend_c_create(void) { return vj::codegen::backend_c_create_impl(); }
Backend* backend_create(TargetArch arch) { return vj::codegen::backend_create_impl(arch); }

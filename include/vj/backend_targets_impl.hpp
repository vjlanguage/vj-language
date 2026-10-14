#pragma once

#include "vj/backend.hpp"

namespace vj::codegen {

Backend* backend_bytecode_create_impl(void);
Backend* backend_x86_64_create_impl(void);
Backend* backend_arm64_create_impl(void);
Backend* backend_riscv64_create_impl(void);
Backend* backend_c_create_impl(void);
Backend* backend_create_impl(TargetArch arch);
void backend_set_formats_impl(Backend* backend, const BackendOutputFormat* formats, size_t count);
void backend_clear_formats_impl(Backend* backend);

}  // namespace vj::codegen

#pragma once

#include "vj/bytecode.hpp"

namespace vj::codegen {

bool bc_verify_impl(const BCModule* module);
BCVerifyResult bc_verify_detailed_impl(const BCModule* module);
void bc_verify_result_free_impl(BCVerifyResult* result);

} // namespace vj::codegen

/** C ABI facade for the C++20 bytecode verifier implementation. */

#include "vj/bytecode.hpp"
#include "vj/bytecode_verify_impl.hpp"

bool bc_verify(const BCModule* module) {
    return vj::codegen::bc_verify_impl(module);
}

BCVerifyResult bc_verify_detailed(const BCModule* module) {
    return vj::codegen::bc_verify_detailed_impl(module);
}

void bc_verify_result_free(BCVerifyResult* result) {
    vj::codegen::bc_verify_result_free_impl(result);
}

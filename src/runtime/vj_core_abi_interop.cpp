/**
 * @file vj_core_abi_interop.cpp
 * @brief C ABI bridge for vj_core version checks.
 */

#include "vj/runtime/vj_core_abi_impl.hpp"
#include "vj/vj_core_abi.hpp"

uint32_t vj_core_abi_version(void) {
    return vj::runtime::core_abi_version_impl();
}

int vj_core_abi_is_compatible(uint32_t required_version) {
    return vj::runtime::core_abi_is_compatible_impl(required_version);
}

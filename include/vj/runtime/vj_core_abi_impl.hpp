#pragma once
/**
 * @file vj_core_abi_impl.hpp
 * @brief C++20 vj_core ABI version implementation hooks.
 */

#include <stdint.h>

namespace vj::runtime {

uint32_t core_abi_version_impl(void);
int core_abi_is_compatible_impl(uint32_t required_version);

}  // namespace vj::runtime

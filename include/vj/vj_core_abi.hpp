#ifndef VJ_CORE_ABI_HPP
#define VJ_CORE_ABI_HPP

#include <stdint.h>

#include "vj/platform.hpp"

#define VJ_CORE_ABI_VERSION 1u

#ifdef __cplusplus
extern "C" {
#endif

VJ_API uint32_t vj_core_abi_version(void);
VJ_API int vj_core_abi_is_compatible(uint32_t required_version);

#ifdef __cplusplus
}  // extern "C"
#endif

#endif

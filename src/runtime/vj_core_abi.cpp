#include "vj/runtime/vj_core_abi_impl.hpp"
#include "vj/vj_core_abi.hpp"

namespace vj::runtime {

uint32_t core_abi_version_impl(void) {
    return VJ_CORE_ABI_VERSION;
}

int core_abi_is_compatible_impl(uint32_t required_version) {
    return static_cast<int>(required_version == VJ_CORE_ABI_VERSION);
}

}  // namespace vj::runtime

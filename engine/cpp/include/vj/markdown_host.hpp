#ifndef VJ_CPP_MARKDOWN_HOST_HPP
#define VJ_CPP_MARKDOWN_HOST_HPP
#include "vj/value_store.hpp"
#include "vj/compiler_host_contract.hpp"

namespace vj::engine::cpp {
// Keep parser-provider headers private to their compiled host implementation.
[[nodiscard]] VjStatus call_markdown_host(ValueStore& values,
    VJCompilerHostIdentity identity, std::uint32_t result_type,
    std::span<const VjValue> arguments, VjValue& result, std::string& error);
} // namespace vj::engine::cpp
#endif

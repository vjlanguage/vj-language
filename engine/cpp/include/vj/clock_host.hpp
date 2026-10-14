#ifndef VJ_CPP_CLOCK_HOST_HPP
#define VJ_CPP_CLOCK_HOST_HPP

#include "vj/value_store.hpp"
#include "vj/compiler_host_contract.hpp"
#include "vj/native_clock.hpp"
#include <bit>
#include <chrono>

namespace vj::engine::cpp {
[[nodiscard]] inline VjStatus call_clock_host(VJCompilerHostIdentity identity,
    std::uint32_t result_type, std::span<const VjValue> arguments,
    VjValue& result, std::string& error) {
    error.clear();
    const auto* contract = vj_compiler_host_contract(identity);
    if (!contract || contract->module != vj_clock_host_module ||
        result_type != static_cast<std::uint32_t>(VJCompilerHostType::Int) ||
        !arguments.empty() || identity == VJCompilerHostIdentity::ClockSleep) {
        error = "C++ clock read identity, result, or argument mismatch";
        return VJ_STATUS_FAILED;
    }
    const auto time=native_clock_read(identity);
    if(!time){error="C++ clock operation is not a synchronous read";return VJ_STATUS_FAILED;}
    result = {VJ_VALUE_INT, 0, std::bit_cast<std::uint64_t>(*time)};
    return VJ_STATUS_OK;
}
} // namespace vj::engine::cpp
#endif

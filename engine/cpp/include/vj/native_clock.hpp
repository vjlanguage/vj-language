#pragma once
#include "vj/compiler_host_contract.hpp"
#include <chrono>
#include <optional>

namespace vj::engine::cpp {
inline std::optional<std::int64_t> native_clock_read(VJCompilerHostIdentity identity) noexcept {
    using namespace std::chrono;
    switch(identity){
    case VJCompilerHostIdentity::ClockUnixSeconds:return duration_cast<seconds>(system_clock::now().time_since_epoch()).count();
    case VJCompilerHostIdentity::ClockUnixMilliseconds:return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
    case VJCompilerHostIdentity::ClockMonotonicMilliseconds:return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
    default:return {};
    }
}
}

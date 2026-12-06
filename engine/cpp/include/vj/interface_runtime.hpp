#pragma once

#include <cstdint>

namespace vj::engine::cpp {

// Internal checked-runtime modules use a reserved high range so they cannot
// alias the stable module numbers published by std.* host contracts.
inline constexpr std::uint32_t interface_runtime_module = 0xffff0002U;

enum class InterfaceOperation : std::uint32_t {
    Box = 1,
    Method = 2,
};

} // namespace vj::engine::cpp

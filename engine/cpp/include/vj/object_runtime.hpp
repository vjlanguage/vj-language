#pragma once

#include <cstdint>

namespace vj::engine::cpp {
inline constexpr std::uint32_t object_runtime_module = 0xffff0004U;
enum class ObjectOperation : std::uint32_t { Construct = 1, Read = 2, Write = 3, Spread = 4, Narrow = 5, Equal = 6, Index = 7, IndexWrite = 8 };
}

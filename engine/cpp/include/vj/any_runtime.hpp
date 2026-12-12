#pragma once

#include <cstdint>

namespace vj::engine::cpp {
inline constexpr std::uint32_t any_runtime_module = 0xffff0001U;
enum class AnyOperation : std::uint32_t { Box = 1, Display = 2, Unbox = 3, MatchesCallable = 4 };
}

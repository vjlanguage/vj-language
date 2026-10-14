#pragma once
#include <cstdint>
namespace vj::engine::cpp {
struct ComponentParameter { std::uint32_t argument; std::uint32_t destination; };

struct ComponentTransfer { std::uint32_t destination; std::uint32_t source; };

} // namespace vj::engine::cpp

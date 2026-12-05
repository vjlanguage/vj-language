#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace vj::engine::cpp {

struct InflatedBytes {
    std::int64_t status;
    std::vector<std::uint8_t> bytes;
};

InflatedBytes inflateEntity(std::span<const std::uint8_t> input,
    std::string_view encoding, std::int64_t limitBytes);

} // namespace vj::engine::cpp

#pragma once

#include <cstdint>
#include <limits>

namespace vj::engine::cpp::detail {

[[nodiscard]] inline constexpr bool advance_value_store_generation(
    std::uint32_t& generation, bool& retired) noexcept {
    if (generation == std::numeric_limits<std::uint32_t>::max()) {
        retired = true;
        return false;
    }
    ++generation;
    return true;
}

} // namespace vj::engine::cpp::detail

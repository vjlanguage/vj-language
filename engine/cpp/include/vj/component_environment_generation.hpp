#pragma once

#include <cstdint>
#include <limits>

namespace vj::engine::cpp {

class ComponentEnvironmentGeneration final {
public:
    [[nodiscard]] constexpr std::int64_t value() const noexcept { return value_; }

    constexpr void advance() noexcept { value_ = next(value_); }

    [[nodiscard]] static constexpr std::int64_t next(std::int64_t value) noexcept {
        return value < std::numeric_limits<std::int64_t>::max() ? value + 1 : value;
    }

private:
    std::int64_t value_ = 0;
};

} // namespace vj::engine::cpp

#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

namespace vj::engine::cpp {

// Complete resource construction is a distinct identity namespace. Neither a
// package capability nor one of its function members identifies this owner.
struct CheckedStorageUnitId final {
    std::array<std::uint8_t, 32> digest{};
    [[nodiscard]] bool valid() const noexcept {
        return std::any_of(digest.begin(), digest.end(), [](auto byte) { return byte != 0; });
    }
    friend bool operator==(const CheckedStorageUnitId&, const CheckedStorageUnitId&) = default;
};

} // namespace vj::engine::cpp

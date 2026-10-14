#pragma once
#include <cstdint>

namespace vj::engine::cpp {
// Process-scoped service epoch plus an accepted job; never an authorization key.
struct DatabaseObservationKey {
    std::uint64_t epoch = 0;
    std::uint64_t job = 0;
    bool available() const noexcept { return epoch != 0 && job != 0; }
    bool operator==(const DatabaseObservationKey&) const = default;
};
}

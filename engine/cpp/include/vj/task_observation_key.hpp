#pragma once
#include <cstdint>

namespace vj::engine::cpp {
// Immutable creation context, not cancellation authority or await ownership.
struct TaskObservationKey {
    std::uint64_t owner = 0, request = 0;
    bool available() const noexcept { return owner != 0 && request != 0; }
    bool operator==(const TaskObservationKey&) const = default;
};
} // namespace vj::engine::cpp

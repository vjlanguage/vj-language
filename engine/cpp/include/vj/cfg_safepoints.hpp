#ifndef VJ_CPP_CFG_SAFEPOINTS_HPP
#define VJ_CPP_CFG_SAFEPOINTS_HPP

#include "vj/component_execution_types.hpp"
#include <optional>
#include <unordered_map>
#include <vector>

namespace vj::engine::cpp {
// Keys refer to the immutable function's instruction storage. Keep that
// storage alive and stationary while using its maps. Call sites, rather
// than result IDs, distinguish calls that return no value.
struct SafepointRoots {
    std::unordered_map<const Instruction*, std::vector<std::uint32_t>> values;
    std::unordered_map<const Instruction*, std::vector<std::uint32_t>> locals;
};
[[nodiscard]] SafepointRoots compute_safepoint_roots(
    const Function& function,
    const std::vector<std::optional<ScalarType>>& value_types);
} // namespace vj::engine::cpp
#endif

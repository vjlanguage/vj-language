#pragma once

#include <cstdlib>
#include <optional>
#include <string>
#include <string_view>

namespace vj::runtime {

// Return an owning snapshot so callers can distinguish an unset variable from
// a present variable whose value is empty without retaining getenv storage.
inline std::optional<std::string> lookup_environment_variable(std::string_view name) {
    const std::string key(name);
    if (const char* value = std::getenv(key.c_str())) return std::string(value);
    return std::nullopt;
}

} // namespace vj::runtime

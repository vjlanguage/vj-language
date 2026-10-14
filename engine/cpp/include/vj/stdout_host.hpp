#ifndef VJ_CPP_STDOUT_HOST_HPP
#define VJ_CPP_STDOUT_HOST_HPP

#include "vj/value_store.hpp"
#include "vj/native_stdout.hpp"

namespace vj::engine::cpp {
[[nodiscard]] inline VjStatus call_stdout_host(ValueStore& values,
    std::span<const VjValue> arguments, VjValue& result, std::string& error, std::FILE* output) {
    error.clear();
    if (!output || arguments.size() != 1) {
        error = "C++ stdout host requires one string and an output stream";
        return VJ_STATUS_FAILED;
    }
    const auto bytes = values.string_view(arguments[0], error);
    if (!bytes) return VJ_STATUS_FAILED;
    if (!native_write_stdout(output, *bytes, error)) return VJ_STATUS_FAILED;
    result = {VJ_VALUE_NULL, 0, 0};
    return VJ_STATUS_OK;
}
} // namespace vj::engine::cpp
#endif

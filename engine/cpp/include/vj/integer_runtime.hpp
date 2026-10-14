#ifndef VJ_CPP_INTEGER_RUNTIME_HPP
#define VJ_CPP_INTEGER_RUNTIME_HPP
#include "vj/native_abi.h"
#include <bit>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
namespace vj::engine::cpp {
inline constexpr std::uint32_t integer_runtime_module = 20;
enum class IntegerOperation : std::uint32_t { Divide = 1, Remainder = 2 };
inline VjStatus call_integer_runtime(IntegerOperation operation,
    std::span<const VjValue> arguments, VjValue& result, std::string& error) {
    error.clear();
    if ((operation != IntegerOperation::Divide && operation != IntegerOperation::Remainder) ||
        arguments.size() != 2 || arguments[0].tag != VJ_VALUE_INT || arguments[1].tag != VJ_VALUE_INT ||
        arguments[0].auxiliary != 0 || arguments[1].auxiliary != 0) {
        error = "C++ integer division requires two canonical Int values"; return VJ_STATUS_FAILED;
    }
    const auto left = std::bit_cast<std::int64_t>(arguments[0].payload);
    const auto right = std::bit_cast<std::int64_t>(arguments[1].payload);
    if (right == 0) { error = "Division by zero"; return VJ_STATUS_FAILED; }
    std::int64_t answer;
    if (left == std::numeric_limits<std::int64_t>::min() && right == -1)
        answer = operation == IntegerOperation::Divide ? left : 0;
    else
        answer = operation == IntegerOperation::Divide ? left / right : left % right;
    result = {VJ_VALUE_INT, 0, std::bit_cast<std::uint64_t>(answer)};
    return VJ_STATUS_OK;
}
}
#endif

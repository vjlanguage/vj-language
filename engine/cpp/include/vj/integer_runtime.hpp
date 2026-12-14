#ifndef VJ_CPP_INTEGER_RUNTIME_HPP
#define VJ_CPP_INTEGER_RUNTIME_HPP
#include "vj/native_abi.h"
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
namespace vj::engine::cpp {
inline constexpr std::uint32_t integer_runtime_module = 20;
enum class IntegerOperation : std::uint32_t {
    Divide = 1, Remainder = 2, BitAnd = 3, BitOr = 4, BitXor = 5, ShiftLeft = 6, ShiftRight = 7,
    Power = 8, FloatPower = 9, FloatRemainder = 10,
};
inline constexpr bool floating_numeric_operation(IntegerOperation operation) noexcept {
    return operation == IntegerOperation::FloatPower || operation == IntegerOperation::FloatRemainder;
}
inline constexpr const char* integer_domain_error(IntegerOperation operation, std::int64_t right) noexcept {
    if ((operation == IntegerOperation::Divide || operation == IntegerOperation::Remainder) && right == 0)
        return "Division by zero";
    if ((operation == IntegerOperation::ShiftLeft || operation == IntegerOperation::ShiftRight) &&
        (right < 0 || right >= 64)) return "Invalid shift count";
    if (operation == IntegerOperation::Power && right < 0) return "Negative integer exponent";
    return nullptr;
}
inline VjStatus call_integer_runtime(IntegerOperation operation,
    std::span<const VjValue> arguments, VjValue& result, std::string& error) {
    error.clear();
    const bool floating = floating_numeric_operation(operation);
    const auto tag = floating ? VJ_VALUE_FLOAT64 : VJ_VALUE_INT;
    if ((operation < IntegerOperation::Divide || operation > IntegerOperation::FloatRemainder) ||
        arguments.size() != 2 || arguments[0].tag != tag || arguments[1].tag != tag ||
        arguments[0].auxiliary != 0 || arguments[1].auxiliary != 0) {
        error = "C++ numeric operation requires two canonical operands"; return VJ_STATUS_FAILED;
    }
    if (floating) {
        const auto left = std::bit_cast<double>(arguments[0].payload);
        const auto right = std::bit_cast<double>(arguments[1].payload);
        const auto answer = operation == IntegerOperation::FloatPower ? std::pow(left, right) : std::fmod(left, right);
        result = {VJ_VALUE_FLOAT64, 0, std::bit_cast<std::uint64_t>(answer)};
        return VJ_STATUS_OK;
    }
    const auto left = std::bit_cast<std::int64_t>(arguments[0].payload);
    const auto right = std::bit_cast<std::int64_t>(arguments[1].payload);
    if (const auto* problem = integer_domain_error(operation, right)) {
        error = problem; return VJ_STATUS_FAILED;
    }
    std::uint64_t bits = 0;
    switch (operation) {
        case IntegerOperation::Divide:
        case IntegerOperation::Remainder: {
            const auto answer = left == std::numeric_limits<std::int64_t>::min() && right == -1
                ? (operation == IntegerOperation::Divide ? left : 0)
                : (operation == IntegerOperation::Divide ? left / right : left % right);
            bits = std::bit_cast<std::uint64_t>(answer);
            break;
        }
        case IntegerOperation::BitAnd: bits = arguments[0].payload & arguments[1].payload; break;
        case IntegerOperation::BitOr: bits = arguments[0].payload | arguments[1].payload; break;
        case IntegerOperation::BitXor: bits = arguments[0].payload ^ arguments[1].payload; break;
        case IntegerOperation::Power: {
            auto base = arguments[0].payload;
            auto exponent = static_cast<std::uint64_t>(right);
            bits = 1;
            while (exponent) {
                if (exponent & 1) bits *= base;
                exponent >>= 1;
                if (exponent) base *= base;
            }
            break;
        }
        case IntegerOperation::ShiftLeft:
        case IntegerOperation::ShiftRight:
            bits = operation == IntegerOperation::ShiftLeft
                ? arguments[0].payload << right
                : std::bit_cast<std::uint64_t>(left >> right);
            break;
        case IntegerOperation::FloatPower:
        case IntegerOperation::FloatRemainder: break;
    }
    result = {VJ_VALUE_INT, 0, bits};
    return VJ_STATUS_OK;
}
}
#endif

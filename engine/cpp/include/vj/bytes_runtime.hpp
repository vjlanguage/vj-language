#ifndef VJ_CPP_BYTES_RUNTIME_HPP
#define VJ_CPP_BYTES_RUNTIME_HPP

#include "vj/value_store.hpp"
#include "vj/utf8_scalars.hpp"
#include <algorithm>
#include <limits>
#include <new>
#include <stdexcept>
#include <vector>

namespace vj::engine::cpp {

enum class BytesOperation : std::uint32_t {
    FromString, Length, ByteAt, Slice, StartsWith, Contains, ContainsAsciiIgnoreCase, Concat,
};

// KMP keeps repeated-prefix payloads linear in the input plus needle length.
inline bool bytes_contains(std::span<const std::uint8_t> input,
    std::span<const std::uint8_t> needle, bool ignore_ascii_case) {
    if (needle.empty()) return true;
    if (needle.size() > input.size()) return false;
    const auto fold = [ignore_ascii_case](std::uint8_t value) {
        return ignore_ascii_case && value >= 'A' && value <= 'Z'
            ? static_cast<std::uint8_t>(value + ('a' - 'A')) : value;
    };
    std::vector<std::size_t> prefix(needle.size());
    for (std::size_t i = 1, matched = 0; i < needle.size(); ++i) {
        while (matched && fold(needle[i]) != fold(needle[matched])) matched = prefix[matched - 1];
        if (fold(needle[i]) == fold(needle[matched])) ++matched;
        prefix[i] = matched;
    }
    for (std::size_t i = 0, matched = 0; i < input.size(); ++i) {
        while (matched && fold(input[i]) != fold(needle[matched])) matched = prefix[matched - 1];
        if (fold(input[i]) == fold(needle[matched])) ++matched;
        if (matched == needle.size()) return true;
    }
    return false;
}

// This tagged host boundary preserves Int(0) separately from Null. Publishing
// ByteAt through scalar CFG additionally requires the general optional type path.
inline VjStatus call_bytes_runtime(ValueStore& values, BytesOperation operation,
    std::span<const VjValue> arguments, VjValue& result, std::string& error) {
    error.clear();
    const auto fail = [&](const char* message) { error = message; return VJ_STATUS_FAILED; };
    std::size_t arity = 0;
    switch (operation) {
    case BytesOperation::FromString: case BytesOperation::Length: arity = 1; break;
    case BytesOperation::ByteAt: case BytesOperation::StartsWith:
    case BytesOperation::Contains: case BytesOperation::ContainsAsciiIgnoreCase:
    case BytesOperation::Concat: arity = 2; break;
    case BytesOperation::Slice: arity = 3; break;
    default: return fail("C++ Bytes operation is invalid");
    }
    if (arguments.size() != arity) return fail("C++ Bytes argument count mismatch");
    try {
        const auto publish = [&](std::span<const std::uint8_t> bytes) {
            const auto value = values.make_bytes(bytes, error);
            if (!value) return VJ_STATUS_FAILED;
            result = *value;
            return VJ_STATUS_OK;
        };
        if (operation == BytesOperation::FromString) {
            const auto text = values.string_view(arguments[0], error);
            if (!text) return VJ_STATUS_FAILED;
            if (!valid_utf8(*text)) return fail("C++ Bytes encoding requires valid UTF-8 String");
            return publish({reinterpret_cast<const std::uint8_t*>(text->data()), text->size()});
        }
        const auto input = values.bytes_view(arguments[0], error);
        if (!input) return VJ_STATUS_FAILED;
        const auto integer = [&](const VjValue& value) {
            return value.tag == VJ_VALUE_INT && value.auxiliary == 0;
        };
        if (operation == BytesOperation::Length) {
            if (input->size() > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))
                return fail("C++ Bytes length exceeds the integer range");
            result = {VJ_VALUE_INT, 0, static_cast<std::uint64_t>(input->size())};
            return VJ_STATUS_OK;
        }
        if (operation == BytesOperation::ByteAt) {
            if (!integer(arguments[1])) return fail("C++ Bytes index requires an integer");
            // Negative signed integers have a payload above INT64_MAX and are
            // out of range for every representable buffer length.
            result = arguments[1].payload >= input->size() ? VjValue{VJ_VALUE_NULL, 0, 0} :
                VjValue{VJ_VALUE_INT, 0, (*input)[static_cast<std::size_t>(arguments[1].payload)]};
            return VJ_STATUS_OK;
        }
        if (operation == BytesOperation::Slice) {
            if (!integer(arguments[1]) || !integer(arguments[2]) ||
                arguments[1].payload > arguments[2].payload || arguments[2].payload > input->size())
                return fail("C++ Bytes slice requires a valid half-open integer range");
            return publish(input->subspan(static_cast<std::size_t>(arguments[1].payload),
                static_cast<std::size_t>(arguments[2].payload - arguments[1].payload)));
        }
        if (operation == BytesOperation::Concat) {
            const auto right = values.bytes_view(arguments[1], error);
            if (!right) return VJ_STATUS_FAILED;
            if (right->size() > std::numeric_limits<std::size_t>::max() - input->size())
                return fail("C++ Bytes concatenation exceeds the container range");
            std::vector<std::uint8_t> joined;
            joined.reserve(input->size() + right->size());
            joined.insert(joined.end(), input->begin(), input->end());
            joined.insert(joined.end(), right->begin(), right->end());
            return publish(joined);
        }
        std::span<const std::uint8_t> needle;
        if (operation == BytesOperation::ContainsAsciiIgnoreCase) {
            const auto text = values.string_view(arguments[1], error);
            if (!text) return VJ_STATUS_FAILED;
            needle = {reinterpret_cast<const std::uint8_t*>(text->data()), text->size()};
            if (std::any_of(needle.begin(), needle.end(), [](auto byte) { return byte > 127; }))
                return fail("C++ Bytes ASCII search requires an ASCII needle");
        } else {
            const auto bytes = values.bytes_view(arguments[1], error);
            if (!bytes) return VJ_STATUS_FAILED;
            needle = *bytes;
        }
        const bool found = operation == BytesOperation::StartsWith ?
            needle.size() <= input->size() && std::equal(needle.begin(), needle.end(), input->begin()) :
            bytes_contains(*input, needle, operation == BytesOperation::ContainsAsciiIgnoreCase);
        result = {VJ_VALUE_BOOL, 0, found ? 1U : 0U};
        return VJ_STATUS_OK;
    } catch (const std::bad_alloc&) {
        return fail("C++ Bytes operation allocation failed");
    } catch (const std::length_error&) {
        return fail("C++ Bytes operation exceeds the container range");
    }
}

} // namespace vj::engine::cpp
#endif

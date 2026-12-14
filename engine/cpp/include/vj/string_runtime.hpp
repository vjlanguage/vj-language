#ifndef VJ_CPP_STRING_RUNTIME_HPP
#define VJ_CPP_STRING_RUNTIME_HPP

#include "vj/value_store.hpp"
#include "vj/utf8_scalars.hpp"
#include "vj/string_unicode.hpp"
#include <array>
#include <bit>
#include <charconv>
#include <limits>

namespace vj::engine::cpp {

enum class StringOperation : std::uint32_t {
    Trim, ToLower, ToUpper, ByteLength, ScalarLength, SliceScalars, Concat, Contains, StartsWith,
    EndsWith, IndexOf, Replace, Split, IntegerToString,
    AllAsciiIn, ScalarAtByte,
};

// String inputs are validated before publishing a result. Result layout is
// supplied by checked lowering for Split; primitive operations do not use it.
inline VjStatus call_string_runtime(ValueStore& values, StringOperation operation,
    std::uint32_t layout, std::span<const VjValue> arguments,
    VjValue& result, std::string& error) {
    error.clear();
    const auto fail = [&](const char* message) {
        error = message;
        return VJ_STATUS_FAILED;
    };
    std::size_t arity = 0;
    switch (operation) {
    case StringOperation::Trim: case StringOperation::ToLower: case StringOperation::ToUpper:
    case StringOperation::ByteLength: case StringOperation::ScalarLength:
    case StringOperation::IntegerToString: arity = 1; break;
    case StringOperation::SliceScalars: case StringOperation::Replace: arity = 3; break;
    case StringOperation::Concat: case StringOperation::Contains:
    case StringOperation::StartsWith: case StringOperation::EndsWith:
    case StringOperation::IndexOf: case StringOperation::Split: arity = 2; break;
    case StringOperation::AllAsciiIn: case StringOperation::ScalarAtByte: arity = 2; break;
    default: return fail("C++ String operation is invalid");
    }
    if (arguments.size() != arity) return fail("C++ String argument count mismatch");
    const auto publish = [&](std::string_view text) {
        const auto value = values.make_string(text, error);
        if (!value) return VJ_STATUS_FAILED;
        result = *value;
        return VJ_STATUS_OK;
    };
    if (operation == StringOperation::IntegerToString) {
        if (arguments[0].tag != VJ_VALUE_INT || arguments[0].auxiliary != 0)
            return fail("C++ String formatting requires an integer");
        std::array<char, 32> buffer{};
        const auto converted = std::to_chars(buffer.data(), buffer.data() + buffer.size(),
            std::bit_cast<std::int64_t>(arguments[0].payload));
        if (converted.ec != std::errc{}) return fail("C++ integer formatting failed");
        return publish(std::string_view(buffer.data(), converted.ptr - buffer.data()));
    }
    std::array<std::string_view, 3> text{};
    const auto text_count = operation == StringOperation::SliceScalars || operation == StringOperation::ScalarAtByte ? 1 : arity;
    for (std::size_t i = 0; i < text_count; ++i) {
        const auto view = values.string_view(arguments[i], error);
        if (!view) return VJ_STATUS_FAILED;
        if (operation != StringOperation::ScalarAtByte && !valid_wtf8(*view))
            return fail("C++ String requires well-formed WTF-8");
        text[i] = *view;
    }
    const auto integer = [&](std::size_t size) {
        if (size > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))
            return fail("C++ String length exceeds the integer range");
        result = {VJ_VALUE_INT, 0, static_cast<std::uint64_t>(size)};
        return VJ_STATUS_OK;
    };
    switch (operation) {
    case StringOperation::Trim: return publish(unicode_trim_space(text[0]));
    case StringOperation::ToLower: return publish(unicode_simple_case(text[0], false));
    case StringOperation::ToUpper: return publish(unicode_simple_case(text[0], true));
    case StringOperation::ByteLength: return integer(text[0].size());
    case StringOperation::ScalarLength: return integer(*utf8_wtf8_count(text[0]));
    case StringOperation::ScalarAtByte: {
        if (arguments[1].tag != VJ_VALUE_INT || arguments[1].auxiliary != 0 ||
            arguments[1].payload >= text[0].size()) return fail("C++ String byte position is out of range");
        const auto offset = static_cast<std::size_t>(arguments[1].payload);
        const auto first = static_cast<unsigned char>(text[0][offset]);
        const auto width = first < 0x80 ? 1U : first < 0xe0 ? 2U : first < 0xf0 ? 3U : 4U;
        if ((first & 0xc0U) == 0x80U || width > text[0].size() - offset ||
            !valid_wtf8(text[0].substr(offset, width))) return fail("C++ String byte position is not a scalar boundary");
        return publish(text[0].substr(offset, width));
    }
    case StringOperation::SliceScalars: {
        for (std::size_t i = 1; i < 3; ++i)
            if (arguments[i].tag != VJ_VALUE_INT || arguments[i].auxiliary != 0 ||
                arguments[i].payload > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()) ||
                arguments[i].payload > std::numeric_limits<std::size_t>::max())
                return fail("C++ String slice requires nonnegative integer positions");
        if (arguments[1].payload > arguments[2].payload)
            return fail("C++ String slice range is reversed");
        const auto start = utf8_wtf8_offset(text[0], arguments[1].payload);
        const auto end = utf8_wtf8_offset(text[0], arguments[2].payload);
        if (!start || !end) return fail("C++ String slice position is out of range");
        return publish(text[0].substr(*start, *end - *start));
    }
    case StringOperation::Concat: {
        const auto joined = values.concatenate_strings(arguments[0], arguments[1], error);
        if (!joined) return VJ_STATUS_FAILED;
        result = *joined;
        return VJ_STATUS_OK;
    }
    case StringOperation::Contains: case StringOperation::StartsWith: case StringOperation::EndsWith: {
        const bool match = operation == StringOperation::Contains ? text[0].find(text[1]) != std::string_view::npos :
            operation == StringOperation::StartsWith ? text[0].starts_with(text[1]) : text[0].ends_with(text[1]);
        result = {VJ_VALUE_BOOL, 0, match ? 1U : 0U};
        return VJ_STATUS_OK;
    }
    case StringOperation::IndexOf: {
        const auto found = text[0].find(text[1]);
        if (found == std::string_view::npos) {
            result = {VJ_VALUE_INT, 0, std::bit_cast<std::uint64_t>(std::int64_t{-1})};
            return VJ_STATUS_OK;
        }
        return integer(*utf8_wtf8_count(text[0].substr(0, found)));
    }
    case StringOperation::AllAsciiIn: {
        bool match = true;
        for (const unsigned char byte : text[0]) {
            if (byte >= 0x80 || text[1].find(static_cast<char>(byte)) == std::string_view::npos) {
                match = false;
                break;
            }
        }
        result = {VJ_VALUE_BOOL, 0, match ? 1U : 0U};
        return VJ_STATUS_OK;
    }
    case StringOperation::Replace: {
        std::string replaced;
        std::size_t position = 0;
        if (text[1].empty()) {
            replaced.append(text[2]);
            while (position < text[0].size()) {
                const auto first = static_cast<unsigned char>(text[0][position]);
                const auto width = first < 0x80 ? 1U : first < 0xe0 ? 2U : first < 0xf0 ? 3U : 4U;
                replaced.append(text[0].substr(position, width));
                replaced.append(text[2]);
                position += width;
            }
        } else {
            while (true) {
                const auto found = text[0].find(text[1], position);
                if (found == std::string_view::npos) break;
                replaced.append(text[0].substr(position, found - position));
                replaced.append(text[2]);
                position = found + text[1].size();
            }
            replaced.append(text[0].substr(position));
        }
        return publish(replaced);
    }
    case StringOperation::Split: {
        if (!values.array_layout_matches(layout, {ValueKind::String}))
            return fail("C++ String split requires a dynamic String-array layout");
        std::vector<VjValue> parts;
        const auto append = [&](std::string_view part) {
            const auto value = values.make_string(part, error);
            if (!value) return false;
            parts.push_back(*value);
            return true;
        };
        std::size_t position = 0;
        if (text[1].empty()) {
            while (position < text[0].size()) {
                const auto first = static_cast<unsigned char>(text[0][position]);
                const auto width = first < 0x80 ? 1U : first < 0xe0 ? 2U : first < 0xf0 ? 3U : 4U;
                if (!append(text[0].substr(position, width))) return VJ_STATUS_FAILED;
                position += width;
            }
        } else {
            while (true) {
                const auto found = text[0].find(text[1], position);
                if (found == std::string_view::npos) break;
                if (!append(text[0].substr(position, found - position))) return VJ_STATUS_FAILED;
                position = found + text[1].size();
            }
            if (!append(text[0].substr(position))) return VJ_STATUS_FAILED;
        }
        const auto array = values.make_typed_array(layout, parts, error);
        if (!array) return VJ_STATUS_FAILED;
        result = *array;
        return VJ_STATUS_OK;
    }
    default: return fail("C++ String operation is invalid");
    }
}
} // namespace vj::engine::cpp
#endif

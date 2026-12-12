#include "vj/ecmascript_regexp.hpp"
#include "vj/native_stack_remaining.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <limits>
#include <utility>

extern "C" {
#include "libregexp.h"
int unicode_to_utf8(std::uint8_t* buffer, unsigned int scalar);
int unicode_from_utf8(const std::uint8_t* input, int length, const std::uint8_t** end);

void* lre_realloc(void*, void* pointer, std::size_t size) {
    if (size != 0) return std::realloc(pointer, size);
    std::free(pointer);
    return nullptr;
}

int lre_check_stack_overflow(void*, std::size_t allocation) {
    constexpr std::size_t unwind_space = 32 * 1024;
    const auto remaining = vj::engine::cpp::current_thread_stack_remaining();
    return remaining <= unwind_space || allocation > remaining - unwind_space;
}

int lre_check_timeout(void*) { return 0; }
}

namespace vj::engine::cpp {
namespace {

constexpr std::array flag_bits{
    std::pair{'d', LRE_FLAG_INDICES}, std::pair{'g', LRE_FLAG_GLOBAL},
    std::pair{'i', LRE_FLAG_IGNORECASE}, std::pair{'m', LRE_FLAG_MULTILINE},
    std::pair{'s', LRE_FLAG_DOTALL}, std::pair{'u', LRE_FLAG_UNICODE},
    std::pair{'v', LRE_FLAG_UNICODE_SETS}, std::pair{'y', LRE_FLAG_STICKY},
};
constexpr int unicode_flags = LRE_FLAG_UNICODE | LRE_FLAG_UNICODE_SETS;

std::optional<int> regex_flags(std::string_view flags) {
    int bits = 0;
    for (const char flag : flags) {
        const auto found = std::find_if(flag_bits.begin(), flag_bits.end(),
            [flag](const auto& item) { return item.first == flag; });
        if (found == flag_bits.end() || (bits & found->second)) return {};
        bits |= found->second;
    }
    if ((bits & unicode_flags) == unicode_flags) return {};
    return bits;
}

std::string canonical_flags(int bits) {
    std::string result;
    for (const auto [flag, bit] : flag_bits)
        if ((bits & bit) != 0) result.push_back(flag);
    return result;
}

void append_utf8(std::string& text, unsigned scalar) {
    std::uint8_t bytes[4];
    const auto size = unicode_to_utf8(bytes, scalar);
    text.append(reinterpret_cast<const char*>(bytes), size);
}

std::u16string utf16(std::string_view value) {
    std::u16string result;
    result.reserve(value.size());
    auto input = reinterpret_cast<const std::uint8_t*>(value.data());
    const auto end = input + value.size();
    while (input < end) {
        const auto scalar = unicode_from_utf8(input, std::min<std::ptrdiff_t>(4, end - input), &input);
        if (scalar < 0) return {};
        if (scalar < 0x10000) {
            result.push_back(static_cast<char16_t>(scalar));
        } else {
            const unsigned extra = static_cast<unsigned>(scalar) - 0x10000;
            result.push_back(static_cast<char16_t>(0xd800 + (extra >> 10)));
            result.push_back(static_cast<char16_t>(0xdc00 + (extra & 0x3ff)));
        }
    }
    return result;
}

std::string escaped_source(std::string_view source, bool unicode_sets) {
    if (source.empty()) return "(?:)";
    std::string result;
    result.reserve(source.size());
    unsigned class_depth = 0;
    bool escaped = false;
    for (std::size_t index = 0; index < source.size(); ++index) {
        const char character = source[index];
        const auto remaining = source.substr(index);
        std::string_view line_escape;
        if (character == '\n') line_escape = "\\n";
        else if (character == '\r') line_escape = "\\r";
        else if (remaining.starts_with("\xe2\x80\xa8")) { line_escape = "\\u2028"; index += 2; }
        else if (remaining.starts_with("\xe2\x80\xa9")) { line_escape = "\\u2029"; index += 2; }
        if (!line_escape.empty()) {
            if (escaped) result.pop_back();
            result.append(line_escape);
        } else {
            if (!escaped) {
                if (character == '[' && (unicode_sets || class_depth == 0)) ++class_depth;
                else if (character == ']' && class_depth != 0) --class_depth;
                else if (character == '/' && class_depth == 0) result.push_back('\\');
            }
            result.push_back(character);
        }
        escaped = !escaped && character == '\\';
    }
    return result;
}

} // namespace

RegExpText RegExpMatch::text(RegExpSpan span) const {
    RegExpText result;
    const auto begin = static_cast<std::size_t>(span.start);
    const auto end = static_cast<std::size_t>(span.end);
    result.display.reserve(end - begin);
    bool split = false;
    for (auto index = begin; index < end; ++index) {
        unsigned scalar = input[index];
        if (scalar >= 0xd800 && scalar <= 0xdfff) {
            const unsigned next = index + 1 < end ? input[index + 1] : 0;
            if (scalar <= 0xdbff && next >= 0xdc00 && next <= 0xdfff) {
                scalar = 0x10000 + ((scalar - 0xd800) << 10) + (next - 0xdc00);
                ++index;
            } else {
                scalar = 0xfffd;
                split = true;
            }
        }
        append_utf8(result.display, scalar);
    }
    if (split) result.code_units.assign(input.begin() + begin, input.begin() + end);
    return result;
}

void EcmascriptRegExp::BytecodeDeleter::operator()(std::uint8_t* value) const noexcept {
    std::free(value);
}

EcmascriptRegExp::EcmascriptRegExp(std::uint8_t* bytecode, std::string source, std::string flags)
    : bytecode_(bytecode), source_(std::move(source)), flags_(std::move(flags)) {}

EcmascriptRegExp::~EcmascriptRegExp() = default;

std::unique_ptr<EcmascriptRegExp> EcmascriptRegExp::compile(
    std::string_view source, std::string_view flags, std::string& error) {
    error.clear();
    const auto bits = regex_flags(flags);
    if (!bits) { error = "invalid regular expression flags"; return {}; }

    std::string encoded(source);
    if ((*bits & unicode_flags) == 0) {
        encoded.clear();
        for (const auto unit : utf16(source)) append_utf8(encoded, unit);
    }
    char message[128]{};
    int length{};
    std::unique_ptr<std::uint8_t, BytecodeDeleter> bytecode(lre_compile(
        &length, message, sizeof(message), encoded.c_str(), encoded.size(), *bits, nullptr));
    if (!bytecode) { error = "invalid regular expression: " + std::string(message); return {}; }

    auto escaped = escaped_source(source, (*bits & LRE_FLAG_UNICODE_SETS) != 0);
    auto result = std::unique_ptr<EcmascriptRegExp>(new EcmascriptRegExp(
        bytecode.release(), std::move(escaped), canonical_flags(*bits)));
    result->names_.resize(static_cast<std::size_t>(lre_get_capture_count(result->bytecode_.get())) - 1);
    if (const auto* name = lre_get_groupnames(result->bytecode_.get())) {
        for (auto& capture : result->names_) {
            capture = name;
            name += capture.size() + LRE_GROUP_NAME_TRAILER_LEN;
        }
    }
    return result;
}

bool EcmascriptRegExp::tracks_last_index() const noexcept {
    return (lre_get_flags(bytecode_.get()) & (LRE_FLAG_GLOBAL | LRE_FLAG_STICKY)) != 0;
}

std::optional<RegExpMatch> EcmascriptRegExp::exec(std::string_view input, std::string& error) const {
    error.clear();
    auto units = utf16(input);
    constexpr auto input_limit = std::numeric_limits<int>::max() / 2;
    if (units.size() > input_limit) { error = "regular expression input is too long"; return {}; }
    const auto index = tracks_last_index() ? std::max<std::int64_t>(last_index_, 0) : 0;
    if (static_cast<std::uint64_t>(index) > units.size()) return {};

    const auto* bytes = reinterpret_cast<const std::uint8_t*>(units.c_str());
    std::vector<std::uint8_t*> captures(lre_get_alloc_count(bytecode_.get()));
    const auto rc = lre_exec(captures.data(), bytecode_.get(), bytes, static_cast<int>(index),
        static_cast<int>(units.size()), 1, nullptr);
    if (rc < 0) { error = "regular expression execution failed"; return {}; }
    if (rc == 0) return {};

    std::vector<std::optional<RegExpSpan>> spans(lre_get_capture_count(bytecode_.get()));
    for (std::size_t capture = 0; capture < spans.size(); ++capture) {
        const auto* start = captures[capture * 2];
        const auto* end = captures[capture * 2 + 1];
        if (start && end) {
            spans[capture] = RegExpSpan{static_cast<int>((start - bytes) / 2),
                static_cast<int>((end - bytes) / 2)};
        }
    }
    return RegExpMatch{std::move(units), std::move(spans)};
}
} // namespace vj::engine::cpp

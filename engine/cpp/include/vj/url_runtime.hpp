#ifndef VJ_CPP_URL_RUNTIME_HPP
#define VJ_CPP_URL_RUNTIME_HPP
#include "vj/value_store.hpp"
#include "vj/utf8_scalars.hpp"
#include <array>
namespace vj::engine::cpp {
namespace url_detail {
inline int hex(unsigned char c) {
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 :
        c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}
inline std::optional<std::string> percent_decode(std::string_view text, bool form) {
    std::string result;
    result.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '%' && text.size() - i >= 3 && hex(text[i+1]) >= 0 && hex(text[i+2]) >= 0) {
            result.push_back(static_cast<char>((hex(text[i+1]) << 4) | hex(text[i+2])));
            i += 2;
        } else if (text[i] == '%' && !form) return std::nullopt;
        else result.push_back(form && text[i] == '+' ? ' ' : text[i]);
    }
    return result;
}
inline std::optional<std::string> decode_path_segment(std::string_view text) {
    auto decoded = percent_decode(text, false);
    if (!decoded || !valid_utf8(*decoded)) return std::nullopt;
    return decoded;
}
// WHATWG replacement decoding preserves BOM and consumes each maximal valid
// prefix of an incomplete sequence before emitting U+FFFD.
inline std::string replacement_utf8(std::string_view bytes) {
    std::string result;
    for (std::size_t i = 0; i < bytes.size();) {
        const auto first = static_cast<unsigned char>(bytes[i]);
        if (first < 0x80) { result.push_back(bytes[i++]); continue; }
        const unsigned width = first >= 0xc2 && first <= 0xdf ? 2 :
            first >= 0xe0 && first <= 0xef ? 3 : first >= 0xf0 && first <= 0xf4 ? 4 : 0;
        if (!width) { result.append("\xef\xbf\xbd"); ++i; continue; }
        unsigned prefix = 1;
        while (prefix < width && prefix < bytes.size() - i) {
            const auto next = static_cast<unsigned char>(bytes[i+prefix]);
            if (next < 0x80 || next > 0xbf || (prefix == 1 &&
                ((first == 0xe0 && next < 0xa0) || (first == 0xed && next > 0x9f) ||
                 (first == 0xf0 && next < 0x90) || (first == 0xf4 && next > 0x8f)))) break;
            ++prefix;
        }
        if (prefix == width) result.append(bytes.substr(i, width));
        else result.append("\xef\xbf\xbd");
        i += prefix;
    }
    return result;
}
}
inline VjStatus decode_url_path_segment(ValueStore& values, std::span<const VjValue> args,
    VjValue& result, std::string& error) {
    error.clear();
    if (args.size() != 1) { error = "C++ URL path decode requires one argument"; return VJ_STATUS_FAILED; }
    const auto text = values.string_view(args[0], error);
    if (!text) return VJ_STATUS_FAILED;
    const auto decoded = url_detail::decode_path_segment(*text);
    if (!decoded) { result = {VJ_VALUE_NULL, 0, 0}; return VJ_STATUS_OK; }
    const auto value = values.make_string(*decoded, error);
    if (!value) return VJ_STATUS_FAILED;
    result = *value;
    return VJ_STATUS_OK;
}
inline VjStatus parse_url_query_pairs(ValueStore& values, std::uint32_t layout,
    std::span<const VjValue> args, VjValue& result, std::string& error) {
    error.clear();
    if (args.size() != 1) { error = "C++ URL query requires one argument"; return VJ_STATUS_FAILED; }
    const auto element = values.array_element_type(layout);
    if (!element || element->kind != ValueKind::Array ||
        !values.array_layout_matches(layout, *element) ||
        !values.array_layout_matches(element->layout, {ValueKind::String})) {
        error = "C++ URL query requires dynamic nested String-array layouts"; return VJ_STATUS_FAILED;
    }
    const auto text = values.string_view(args[0], error);
    if (!text) return VJ_STATUS_FAILED;
    if (!valid_utf8(*text)) { error = "C++ URL query input requires valid UTF-8"; return VJ_STATUS_FAILED; }
    auto query = *text;
    if (query.starts_with('?')) query.remove_prefix(1);
    std::vector<VjValue> pairs;
    while (!query.empty()) {
        const auto ampersand = query.find('&');
        const auto item = query.substr(0, ampersand);
        if (!item.empty()) {
            const auto equal = item.find('=');
            const auto name = item.substr(0, equal);
            const auto content = equal == std::string_view::npos ? std::string_view{} : item.substr(equal+1);
            const auto key = values.make_string(url_detail::replacement_utf8(*url_detail::percent_decode(name, true)), error);
            if (!key) return VJ_STATUS_FAILED;
            const auto value = values.make_string(url_detail::replacement_utf8(*url_detail::percent_decode(content, true)), error);
            if (!value) return VJ_STATUS_FAILED;
            const auto pair = values.make_typed_array(element->layout, std::array{*key, *value}, error);
            if (!pair) return VJ_STATUS_FAILED;
            pairs.push_back(*pair);
        }
        if (ampersand == std::string_view::npos) break;
        query.remove_prefix(ampersand+1);
    }
    const auto value = values.make_typed_array(layout, pairs, error);
    if (!value) return VJ_STATUS_FAILED;
    result = *value;
    return VJ_STATUS_OK;
}
}
#endif

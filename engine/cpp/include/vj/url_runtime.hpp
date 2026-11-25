#ifndef VJ_CPP_URL_RUNTIME_HPP
#define VJ_CPP_URL_RUNTIME_HPP
#include "vj/value_store.hpp"
#include "vj/text_decoding.hpp"
#include "vj/utf8_scalars.hpp"
#include <array>
#include <utility>
namespace vj::engine::cpp {
namespace url_detail {
inline int hex(unsigned char c) {
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 :
        c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}
template <bool Form>
inline auto percent_decode(std::string_view text) {
    std::string result;
    result.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '%' && text.size() - i >= 3 && hex(text[i+1]) >= 0 && hex(text[i+2]) >= 0) {
            result.push_back(static_cast<char>((hex(text[i+1]) << 4) | hex(text[i+2])));
            i += 2;
        } else if (text[i] == '%') {
            if constexpr (!Form) return std::optional<std::string>{};
            result.push_back('%');
        } else {
            result.push_back(Form && text[i] == '+' ? ' ' : text[i]);
        }
    }
    if constexpr (Form) return result;
    else return std::optional<std::string>{std::move(result)};
}
inline std::optional<std::string> decode_path_segment(std::string_view text) {
    auto decoded = percent_decode<false>(text);
    if (!decoded || !valid_utf8(*decoded)) return std::nullopt;
    return decoded;
}
inline std::vector<std::pair<std::string, std::string>> parse_query_pairs(
    std::string_view query) {
    if (query.starts_with('?')) query.remove_prefix(1);
    std::vector<std::pair<std::string, std::string>> pairs;
    while (!query.empty()) {
        const auto ampersand = query.find('&');
        const auto item = query.substr(0, ampersand);
        if (!item.empty()) {
            const auto equal = item.find('=');
            const auto name = item.substr(0, equal);
            const auto content = equal == std::string_view::npos
                ? std::string_view{}
                : item.substr(equal + 1);
            // Form decoding preserves malformed percent escapes and applies
            // WHATWG UTF-8 replacement after percent-decoding the octets.
            pairs.emplace_back(decode_utf8_replacement(percent_decode<true>(name)),
                               decode_utf8_replacement(percent_decode<true>(content)));
        }
        if (ampersand == std::string_view::npos) break;
        query.remove_prefix(ampersand + 1);
    }
    return pairs;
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
    const auto decoded_pairs = url_detail::parse_query_pairs(*text);
    std::vector<VjValue> pairs;
    pairs.reserve(decoded_pairs.size());
    for (const auto& [name, content] : decoded_pairs) {
        const auto key = values.make_string(name, error);
        if (!key) return VJ_STATUS_FAILED;
        const auto value = values.make_string(content, error);
        if (!value) return VJ_STATUS_FAILED;
        const auto pair = values.make_typed_array(element->layout, std::array{*key, *value}, error);
        if (!pair) return VJ_STATUS_FAILED;
        pairs.push_back(*pair);
    }
    const auto value = values.make_typed_array(layout, pairs, error);
    if (!value) return VJ_STATUS_FAILED;
    result = *value;
    return VJ_STATUS_OK;
}
}
#endif

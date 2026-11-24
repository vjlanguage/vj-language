#pragma once
#include "vj/http_multipart_framing.hpp"
#include "vj/http_text_decoding.hpp"
#include <algorithm>
#include <map>
#include <cstdint>

namespace vj::engine::cpp {
inline bool http_mime_token(unsigned char c) {
    return c > 32 && c < 127 && std::string_view("()<>@,;:\\\"/[]?=").find(c) == std::string_view::npos;
}
inline std::string http_ascii_lower(std::string_view text) {
    std::string result(text);
    for (char& c : result) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return result;
}
inline std::string_view http_mime_trim(std::string_view text) {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) text.remove_prefix(1);
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t')) text.remove_suffix(1);
    return text;
}
struct HttpMimeParameters {
    std::string type;
    std::map<std::string, std::string> parameters;
};
// A strict HTTP MIME subset: ordinary token/quoted parameters, ASCII OWS.
// Extended RFC 2231 parameters are retained by name, never silently decoded.
inline std::optional<HttpMimeParameters> http_mime_parameters(std::string_view input, std::string& error) {
    error.clear();
    auto fail = [&]() -> std::optional<HttpMimeParameters> { error = "Invalid MIME parameter syntax"; return std::nullopt; };
    const auto semicolon = input.find(';');
    auto base = http_mime_trim(input.substr(0, semicolon));
    if (base.empty()) return fail();
    auto slash = base.find('/');
    for (std::size_t i = 0; i < base.size(); ++i) {
        if (i == slash) continue;
        if (!http_mime_token(static_cast<unsigned char>(base[i]))) return fail();
    }
    if (slash == 0 || slash == base.size() - 1) return fail();
    HttpMimeParameters result{http_ascii_lower(base), {}};
    if (semicolon == std::string_view::npos) return result;
    input.remove_prefix(semicolon);
    while (!input.empty()) {
        if (input.front() != ';') return fail();
        input.remove_prefix(1); input = http_mime_trim(input);
        if (input.empty()) return fail();
        std::size_t length = 0;
        while (length < input.size() && http_mime_token(static_cast<unsigned char>(input[length]))) ++length;
        if (!length) return fail();
        auto key = http_ascii_lower(input.substr(0, length));
        input.remove_prefix(length); input = http_mime_trim(input);
        if (input.empty() || input.front() != '=') return fail();
        input.remove_prefix(1); input = http_mime_trim(input);
        if (input.empty()) return fail();
        std::string value;
        if (input.front() == '"') {
            input.remove_prefix(1);
            bool closed = false;
            while (!input.empty()) {
                unsigned char c = input.front(); input.remove_prefix(1);
                if (c == '"') { closed = true; break; }
                if (c == '\\') {
                    if (input.empty()) return fail();
                    c = input.front(); input.remove_prefix(1);
                }
                if ((c < 32 && c != '\t') || c == 127) return fail();
                value.push_back(static_cast<char>(c));
            }
            if (!closed) return fail();
        } else {
            length = 0;
            while (length < input.size() && http_mime_token(static_cast<unsigned char>(input[length]))) ++length;
            if (!length) return fail();
            value.assign(input.substr(0, length)); input.remove_prefix(length);
        }
        const auto [entry, inserted] = result.parameters.emplace(key, value);
        if (!inserted && entry->second != value) return fail();
        input = http_mime_trim(input);
    }
    return result;
}
struct HttpDecodedMultipartPart {
    std::string field_name;
    std::optional<std::string> file_name, content_type, text;
    std::vector<std::uint8_t> bytes;
};
inline std::optional<std::vector<HttpDecodedMultipartPart>> http_decode_multipart(
    std::string_view body, std::string_view content_type,
    vj::cpp_runtime::HttpMultipartFramingLimits limits, std::string& error) {
    auto fail = [&](const char* reason) -> std::optional<std::vector<HttpDecodedMultipartPart>> {
        error = reason; return std::nullopt;
    };
    auto media = http_mime_parameters(content_type, error);
    if (!media) return std::nullopt;
    if (media->type != "multipart/form-data") return fail("Expected multipart/form-data");
    const auto boundary = media->parameters.find("boundary");
    if (boundary == media->parameters.end()) return fail("Multipart boundary missing");
    auto raw = vj::cpp_runtime::http_multipart_framing(body, boundary->second, limits, error);
    if (!raw) return std::nullopt;
    std::vector<HttpDecodedMultipartPart> result;
    std::size_t file_count = 0;
    std::size_t field_count = 0;
    for (const auto& part : *raw) {
        std::optional<HttpMimeParameters> disposition;
        std::optional<std::string> part_type;
        std::optional<std::string> charset;
        std::size_t header_count = 0;
        auto headers = part.headers;
        while (!headers.empty()) {
            if (++header_count > limits.maximum_headers_per_part)
                return fail("Multipart header count limit exceeded");
            auto end = headers.find("\r\n");
            auto line = headers.substr(0, end);
            auto colon = line.find(':');
            if (colon == std::string_view::npos || colon == 0) return fail("Invalid multipart header");
            for (unsigned char c : line.substr(0, colon)) if (!http_mime_token(c)) return fail("Invalid multipart header name");
            auto name = http_ascii_lower(line.substr(0, colon));
            auto value = http_mime_trim(line.substr(colon + 1));
            for (unsigned char c : value) if ((c < 32 && c != '\t') || c == 127) return fail("Invalid multipart header value");
            if (name == "content-disposition") {
                if (disposition) return fail("Duplicate Content-Disposition");
                disposition = http_mime_parameters(value, error);
                if (!disposition) return std::nullopt;
            } else if (name == "content-type") {
                if (part_type) return fail("Duplicate multipart Content-Type");
                auto parsed = http_mime_parameters(value, error);
                if (!parsed || parsed->type.find('/') == std::string::npos) return fail("Invalid multipart Content-Type");
                const auto encoding = parsed->parameters.find("charset");
                if (encoding != parsed->parameters.end()) charset = http_ascii_lower(encoding->second);
                part_type = http_latin1_text(value);
            } else if (name == "content-transfer-encoding") {
                return fail("Multipart transfer encoding is unsupported");
            }
            if (end == std::string_view::npos) break;
            headers.remove_prefix(end + 2);
        }
        if (!disposition || disposition->type != "form-data") return fail("Multipart form-data disposition missing");
        const auto field = disposition->parameters.find("name");
        if (field == disposition->parameters.end()) return fail("Multipart field name missing");
        // RFC 7578 prohibits filename*. Unknown extension parameters remain
        // ignorable; rejecting every parameter containing '*' is overbroad.
        if (std::any_of(disposition->parameters.begin(), disposition->parameters.end(),
                [](const auto& parameter) { return parameter.first.starts_with("filename*"); }))
            return fail("Extended multipart filename parameter unsupported");
        HttpDecodedMultipartPart decoded;
        decoded.field_name = http_utf8_metadata(field->second);
        const auto file = disposition->parameters.find("filename");
        if (file != disposition->parameters.end()) {
            if (++file_count > limits.maximum_files) return fail("Multipart file count limit exceeded");
            auto filename = std::string_view(file->second);
            const auto separator = filename.find_last_of("/\\");
            if (separator != std::string_view::npos) filename.remove_prefix(separator + 1);
            decoded.file_name = http_utf8_metadata(filename);
        } else {
            if (++field_count > limits.maximum_fields) return fail("Multipart field count limit exceeded");
            if (charset && *charset != "utf-8" && *charset != "utf8") return fail("Multipart text charset unsupported");
            decoded.text = http_utf8_text(part.bytes);
            if (decoded.field_name == "_charset_" && http_ascii_lower(*decoded.text) != "utf-8" && http_ascii_lower(*decoded.text) != "utf8")
                return fail("Multipart default charset unsupported");
        }
        decoded.content_type = std::move(part_type);
        decoded.bytes.assign(part.bytes.begin(), part.bytes.end());
        result.push_back(std::move(decoded));
    }
    return result;
}
} // namespace vj::engine::cpp

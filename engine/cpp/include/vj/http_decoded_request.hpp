#pragma once
#include "vj/http_multipart_decoding.hpp"
#include "vj/http_transport.hpp"
#include <memory>
#include <optional>
namespace vj::engine::cpp {
class NativeResource;
using HttpMultipartValueInput = HttpDecodedMultipartPart;
// Protocol decoding owns text conversion and multipart parsing. This input
// carries their explicit results; binary buffers never pass through String.
struct HttpRequestValueInput {
    std::string method, path, query, body_text, remote_address, url;
    std::string http_version = "1.1";
    int http_version_major = 1;
    int http_version_minor = 1;
    std::vector<std::pair<std::string, std::string>> headers;
    std::vector<std::pair<std::string, std::string>> raw_headers;
    std::vector<std::pair<std::string, std::string>> raw_trailers;
    std::vector<std::uint8_t> body_bytes;
    std::vector<HttpMultipartValueInput> multipart_parts;
    std::optional<std::string> multipart_error;
    std::shared_ptr<NativeResource> node_request;
    bool secure = false;
};
// The transport currently accepts plain HTTP only. Decode its owned wire data
// before allocating VJ values; multipart failures publish no partial parts.
inline HttpRequestValueInput http_decode_request(HttpTransportRequest wire,
    vj::cpp_runtime::HttpMultipartFramingLimits limits = {}) {
    HttpRequestValueInput input;
    const auto take_latin1 = [](std::string& bytes) {
        if (simdutf::validate_ascii(bytes.data(), bytes.size())) return std::move(bytes);
        return decode_latin1_text(bytes);
    };
    input.method = take_latin1(wire.method);
    input.path = take_latin1(wire.path);
    input.query = take_latin1(wire.query);
    input.remote_address = take_latin1(wire.remote_address);
    input.url = take_latin1(wire.url);
    input.http_version = std::move(wire.http_version);
    input.http_version_major = wire.http_version_major;
    input.http_version_minor = wire.http_version_minor;
    input.body_bytes.assign(wire.body.begin(), wire.body.end());
    std::optional<std::string_view> content_type;
    bool duplicate_type = false;
    bool multipart_request = false;
    for (auto& [name, value] : wire.headers) {
        // HTTP field names are case-insensitive. Canonicalize them once at
        // the transport boundary so every VJ middleware can use the stored
        // lowercase name without allocating a managed temporary per lookup.
        for (char& c : name) {
            if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        }
        if (name == "content-type") {
            if (content_type) duplicate_type = true;
            else content_type = value;
        }
    }
    if (!duplicate_type && content_type) {
        multipart_request = http_ascii_lower(http_mime_trim(
            content_type->substr(0, content_type->find(';')))) == "multipart/form-data";
    }
    // Multipart handlers consume the typed parts and exact bodyBytes. Keeping
    // a second lossy text copy of the entire binary entity is not part of the
    // Request.body convenience contract.
    input.body_text = multipart_request
        ? std::string{}
        : decode_utf8_replacement(wire.body, Utf8BomPolicy::RemoveInitial);
    if (duplicate_type) {
        input.multipart_error = "Duplicate request Content-Type";
    } else if (multipart_request) {
        std::string error;
        auto parts = http_decode_multipart(wire.body, *content_type, limits, error);
        if (parts) input.multipart_parts = std::move(*parts);
        else input.multipart_error = std::move(error);
    }
    // Content-Type above borrows the wire bytes until multipart parsing ends.
    for (auto& field : wire.headers) {
        auto& value = field.second;
        if (!simdutf::validate_ascii(value.data(), value.size())) value = decode_latin1_text(value);
    }
    for (auto& field : wire.raw_headers) {
        auto& value = field.second;
        if (!simdutf::validate_ascii(value.data(), value.size())) value = decode_latin1_text(value);
    }
    for (auto& field : wire.raw_trailers) {
        auto& value = field.second;
        if (!simdutf::validate_ascii(value.data(), value.size())) value = decode_latin1_text(value);
    }
    input.headers = std::move(wire.headers);
    input.raw_headers = std::move(wire.raw_headers);
    input.raw_trailers = std::move(wire.raw_trailers);
    return input;
}
}

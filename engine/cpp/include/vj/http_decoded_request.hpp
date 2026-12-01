#pragma once
#include "vj/http_multipart_decoding.hpp"
#include "vj/http_transport.hpp"
#include <optional>
namespace vj::engine::cpp {
using HttpMultipartValueInput = HttpDecodedMultipartPart;
// Protocol decoding owns text conversion and multipart parsing. This input
// carries their explicit results; binary buffers never pass through String.
struct HttpRequestValueInput {
    std::string method, path, query, body_text, remote_address;
    std::vector<std::pair<std::string, std::string>> headers;
    std::vector<std::uint8_t> body_bytes;
    std::vector<HttpMultipartValueInput> multipart_parts;
    std::optional<std::string> multipart_error;
    bool secure = false;
};
// The transport currently accepts plain HTTP only. Decode its owned wire data
// before allocating VJ values; multipart failures publish no partial parts.
inline HttpRequestValueInput http_decode_request(const HttpTransportRequest& wire,
    vj::cpp_runtime::HttpMultipartFramingLimits limits = {}) {
    HttpRequestValueInput input;
    input.method = decode_latin1_text(wire.method);
    input.path = decode_latin1_text(wire.path);
    input.query = decode_latin1_text(wire.query);
    input.remote_address = decode_latin1_text(wire.remote_address);
    input.body_bytes.assign(wire.body.begin(), wire.body.end());
    std::optional<std::string_view> content_type;
    bool duplicate_type = false;
    bool multipart_request = false;
    input.headers.reserve(wire.headers.size());
    for (const auto& [name, value] : wire.headers) {
        // HTTP field names are case-insensitive. Canonicalize them once at
        // the transport boundary so every VJ middleware can use the stored
        // lowercase name without allocating a managed temporary per lookup.
        auto canonical_name = http_ascii_lower(name);
        if (canonical_name == "content-type") {
            if (content_type) duplicate_type = true;
            else content_type = value;
        }
        input.headers.emplace_back(std::move(canonical_name), decode_latin1_text(value));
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
    return input;
}
}

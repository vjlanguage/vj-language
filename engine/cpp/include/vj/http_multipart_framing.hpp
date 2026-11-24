#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace vj::cpp_runtime {

// Views borrow the complete buffered body. The caller owns it until conversion
// into checked Request values finishes. No input bytes are changed.
struct HttpMultipartRawPart {
    std::string_view headers;
    std::string_view bytes;
};

struct HttpMultipartFramingLimits {
    std::size_t maximum_parts = 512;
    std::size_t maximum_header_bytes = 64 * 1024;
    std::size_t maximum_headers_per_part = 32;
    std::size_t maximum_files = 256;
    std::size_t maximum_fields = 256;
    std::size_t maximum_part_bytes = 10 * 1024 * 1024;
};

inline std::optional<std::vector<HttpMultipartRawPart>> http_multipart_framing(
    std::string_view body, std::string_view boundary,
    HttpMultipartFramingLimits limits, std::string& error) {
    error.clear();
    auto fail = [&](const char* message)
        -> std::optional<std::vector<HttpMultipartRawPart>> {
        error = message;
        return std::nullopt;
    };
    if (boundary.empty() || boundary.size() > 70 || boundary.back() == ' ') {
        return fail("Invalid multipart boundary length or trailing space");
    }
    for (unsigned char c : boundary) {
        const bool alphanumeric = (c >= 'a' && c <= 'z') ||
            (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
        if (!alphanumeric && std::string_view("'()+_,-./:=? ").find(c) ==
                std::string_view::npos) {
            return fail("Invalid multipart boundary character");
        }
    }
    const std::string marker = "--" + std::string(boundary);
    struct Delimiter { std::size_t start, after; bool final; };
    // A matching prefix alone is data. Only a complete delimiter line ends a
    // part, following Go mime/multipart's boundary suffix validation principle.
    auto delimiter = [&](std::size_t search) -> std::optional<Delimiter> {
        while (search < body.size()) {
            const auto start = body.find(marker, search);
            if (start == std::string_view::npos) return std::nullopt;
            const bool line_start = start == 0 ||
                (start >= 2 && body.substr(start - 2, 2) == "\r\n");
            std::size_t after = start + marker.size();
            bool final = false;
            if (body.substr(after, 2) == "--") { final = true; after += 2; }
            while (after < body.size() && (body[after] == ' ' || body[after] == '\t')) ++after;
            if (line_start && body.substr(after, 2) == "\r\n") {
                return Delimiter{start, after + 2, final};
            }
            if (line_start && final && after == body.size()) {
                return Delimiter{start, after, true};
            }
            search = start + marker.size();
        }
        return std::nullopt;
    };
    auto current = delimiter(0);
    if (!current) return fail("Multipart opening delimiter missing");
    std::vector<HttpMultipartRawPart> parts;
    while (!current->final) {
        if (parts.size() >= limits.maximum_parts) return fail("Multipart part limit exceeded");
        const std::size_t headers_start = current->after;
        std::size_t data_start;
        std::size_t headers_end;
        if (body.substr(headers_start, 2) == "\r\n") {
            headers_end = headers_start;
            data_start = headers_start + 2;
        } else {
            headers_end = body.find("\r\n\r\n", headers_start);
            if (headers_end == std::string_view::npos) return fail("Multipart headers truncated");
            data_start = headers_end + 4;
        }
        if (headers_end - headers_start > limits.maximum_header_bytes) {
            return fail("Multipart header byte limit exceeded");
        }
        auto intervening = delimiter(headers_start);
        if (intervening && intervening->start < data_start) {
            return fail("Multipart delimiter encountered inside headers");
        }
        auto next = intervening;
        if (!next || next->start < 2 || next->start - 2 < data_start) {
            return fail("Multipart closing delimiter missing");
        }
        const auto part_bytes = body.substr(data_start, next->start - 2 - data_start);
        if (part_bytes.size() > limits.maximum_part_bytes) {
            return fail("Multipart part size limit exceeded");
        }
        parts.push_back({body.substr(headers_start, headers_end - headers_start), part_bytes});
        current = next;
    }
    return parts;
}

} // namespace vj::cpp_runtime

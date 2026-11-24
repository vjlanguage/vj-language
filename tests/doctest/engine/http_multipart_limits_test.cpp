#include "doctest/doctest.h"

#include "vj/http_multipart_decoding.hpp"

#include <cstddef>
#include <string>
#include <string_view>

namespace {
std::string multipart_body(std::size_t count, bool file_parts, std::string_view payload = "x") {
    std::string body;
    for (std::size_t index = 0; index < count; ++index) {
        body += "--b\r\nContent-Disposition: form-data; name=value";
        if (file_parts) body += "; filename=file.bin";
        body += "\r\n\r\n";
        body.append(payload);
        body += "\r\n";
    }
    body += "--b--";
    return body;
}
}

TEST_CASE("HTTP multipart limits match the Rust request parser contract") {
    using namespace vj::engine::cpp;

    const vj::cpp_runtime::HttpMultipartFramingLimits defaults;
    CHECK(defaults.maximum_parts == 512);
    CHECK(defaults.maximum_header_bytes == 64 * 1024);
    CHECK(defaults.maximum_headers_per_part == 32);
    CHECK(defaults.maximum_files == 256);
    CHECK(defaults.maximum_fields == 256);
    CHECK(defaults.maximum_part_bytes == 10 * 1024 * 1024);

    std::string error;
    vj::cpp_runtime::HttpMultipartFramingLimits limits;
    limits.maximum_parts = 2;
    limits.maximum_files = 10;
    limits.maximum_fields = 10;
    CHECK_FALSE(http_decode_multipart(
        multipart_body(3, false), "multipart/form-data; boundary=b", limits, error));

    limits.maximum_parts = 10;
    limits.maximum_files = 1;
    CHECK_FALSE(http_decode_multipart(
        multipart_body(2, true), "multipart/form-data; boundary=b", limits, error));

    limits.maximum_files = 10;
    limits.maximum_fields = 1;
    CHECK_FALSE(http_decode_multipart(
        multipart_body(2, false), "multipart/form-data; boundary=b", limits, error));

    limits.maximum_fields = 10;
    limits.maximum_part_bytes = 4;
    CHECK(http_decode_multipart(
        multipart_body(1, false, "1234"), "multipart/form-data; boundary=b", limits, error));
    CHECK_FALSE(http_decode_multipart(
        multipart_body(1, false, "12345"), "multipart/form-data; boundary=b", limits, error));

    const std::string two_headers =
        "--b\r\nContent-Disposition: form-data; name=x\r\nX-Test: value\r\n\r\ndata\r\n--b--";
    limits.maximum_part_bytes = 10;
    limits.maximum_headers_per_part = 1;
    CHECK_FALSE(http_decode_multipart(
        two_headers, "multipart/form-data; boundary=b", limits, error));

    limits.maximum_headers_per_part = 2;
    limits.maximum_header_bytes = 8;
    CHECK_FALSE(http_decode_multipart(
        two_headers, "multipart/form-data; boundary=b", limits, error));
}

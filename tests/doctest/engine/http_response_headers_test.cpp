#include "doctest/doctest.h"

#include "vj/http_response_headers.hpp"

#include <string>
#include <utility>
#include <vector>

using Headers = std::vector<std::pair<std::string, std::string>>;
using vj::engine::cpp::validate_http_response_headers;

TEST_CASE("HTTP response headers preserve valid UTF-8 fields") {
    const Headers headers{{"content-type", "text/plain"}, {"x-text", "雪"}};
    const auto result = validate_http_response_headers(headers);
    CHECK(result.valid);
    CHECK(result.invalid_header_index == headers.size());
}

TEST_CASE("HTTP response framing fields remain transport-owned for HEAD") {
    const Headers head_length{{"Content-Length", "12"}};
    const auto rejected = validate_http_response_headers(head_length);
    CHECK_FALSE(rejected.valid);
    CHECK(rejected.invalid_header_index == 0);
}

TEST_CASE("HTTP response headers reject invalid syntax and transport-owned framing") {
    CHECK_FALSE(validate_http_response_headers(Headers{{"bad name", "value"}}).valid);
    CHECK_FALSE(validate_http_response_headers(Headers{{"x-test", "bad\nvalue"}}).valid);
    CHECK_FALSE(validate_http_response_headers(
        Headers{{"x-test", std::string(1, '\x7f')}}).valid);
    CHECK_FALSE(validate_http_response_headers(Headers{{"content-length", "1"}}).valid);
    CHECK_FALSE(validate_http_response_headers(
        Headers{{"transfer-encoding", "chunked"}}).valid);
}

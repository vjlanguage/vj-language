#include "doctest/doctest.h"

#include "vj/http_response_headers.hpp"

#include <string>
#include <utility>
#include <vector>

using Headers = std::vector<std::pair<std::string, std::string>>;
using vj::engine::cpp::validate_http_response_headers;

TEST_CASE("HTTP response headers preserve UTF-8 strings") {
    const Headers headers{{"content-type", "text/plain"}, {"x-text", "雪"}, {"x-tab", "a\tb"}};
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
    CHECK_FALSE(validate_http_response_headers(Headers{{"x-test", std::string(1, '\x7f')}}).valid);
    CHECK_FALSE(
        validate_http_response_headers(Headers{{"x-text", std::string(1, static_cast<char>(0x80))}})
            .valid);
    CHECK_FALSE(validate_http_response_headers(Headers{{"content-length", "1"}}).valid);
    CHECK_FALSE(validate_http_response_headers(Headers{{"transfer-encoding", "chunked"}}).valid);
}

TEST_CASE("HTTP response headers reject ambiguous duplicates and retain Set-Cookie") {
    CHECK_FALSE(validate_http_response_headers(
                    Headers{{"content-type", "text/plain"}, {"Content-Type", "application/json"}})
                    .valid);
    CHECK(validate_http_response_headers(
              Headers{{"set-cookie", "a=1; Path=/"}, {"Set-Cookie", "b=2; Path=/"}})
              .valid);
    CHECK_FALSE(validate_http_response_headers(Headers{{"Date", "caller-value"}}).valid);
    CHECK(validate_http_response_headers(Headers{{"uWebSockets", "caller-value"}}).valid);

    Headers many_unique_headers;
    many_unique_headers.reserve(4097);
    for (std::size_t index = 0; index < 4096; ++index)
        many_unique_headers.emplace_back("x-" + std::to_string(index), "value");
    const auto many_unique_result = validate_http_response_headers(many_unique_headers);
    CHECK(many_unique_result.valid);

    many_unique_headers.emplace_back("X-0", "duplicate");
    const auto duplicate = validate_http_response_headers(many_unique_headers);
    CHECK_FALSE(duplicate.valid);
    CHECK(duplicate.invalid_header_index == 4096);
}
